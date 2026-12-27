// From pcrecomp by sp00nz, https://github.com/sp00nznet/pcrecomp, copyright (c) 2026 sp00nz
// License: MIT. Translated from Python to C and changed for this project on 2026-12-27.
#include "body.h"

#include <string.h>

#define LEAVE "{ RECOMP_REGS_OUT(); return; }"
#define LEAVE_FRAME "{ RECOMP_EH_LEAVE(); RECOMP_REGS_OUT(); return; }"
#define FLAG_WINDOW 32

static const char *const locals[] = {
    "int _fpu_cmp = 0;", "uint32_t _cf = 0;", "int _df = 1;", "uint32_t _flag_k = FK_NONE;", "uint32_t _flag_a = 0, _flag_b = 0;", "uint32_t _itail_tgt = 0;",
    "RECOMP_REGS_LOCALS",
};

static const char *const flag_readers[] = {"adc", "sbb", "rcl", "rcr", "pushfd", "pushf", "lahf", "cmc", "into", "loope", "loopne", NULL};
static const char *const flag_writers[] = {
    "cmp", "test", "add", "sub", "and", "or", "xor", "neg", "clc", "stc", "sahf", "popfd", "popf", "bt", "bts", "btr", "btc", "cmpxchg", "xadd", "imul", "mul",
    "scasb", "scasd", "cmpsb", "cmpsd", NULL,
};

void writer_open(writer_t *writer, tracer_t *tracer, const bool *lifted)
{
    task_t *task = tracer->task;
    size_t size = tracer->range.end - tracer->range.start;
    *writer = (writer_t){.tracer = tracer, .arms = {.task = task}, .cases = {.task = task}};
    lifter_open(&writer->lifter, tracer->program, lifted);
    writer->member = task_take(task, size, sizeof *writer->member);
    writer->leader = task_take(task, size, sizeof *writer->leader);
    writer->target = task_take(task, size, sizeof *writer->target);
}

static bool has(const writer_t *writer, const uint32_t *stamps, uint32_t address)
{
    return in_code_range(writer->tracer->program, address) && stamps[address - writer->tracer->range.start] == writer->stamp;
}

static void put(const writer_t *writer, uint32_t *stamps, uint32_t address)
{
    if (in_code_range(writer->tracer->program, address))
        stamps[address - writer->tracer->range.start] = writer->stamp;
}

static void collect(writer_t *writer, const walk_t *walk)
{
    writer->stamp++;
    writer->count = 0;
    if (walk->reached.count > writer->room) {
        writer->room = walk->reached.count * 2;
        writer->code = task_resize(writer->tracer->task, writer->code, writer->room, sizeof *writer->code);
    }
    for (size_t i = 0; i < walk->reached.count; i++) {
        const instruction_t *instruction = decode(&writer->tracer->decoder, walk->reached.list[i], walk->end);
        if (!instruction)
            task_stop(writer->tracer->task, "0x%08X: an instruction reaches out of its function", (unsigned)walk->reached.list[i]);
        writer->code[writer->count++] = instruction;
        put(writer, writer->member, instruction->address);
    }
}

static void mark_leaders(writer_t *writer, const body_t *body)
{
    uint32_t first = writer->code[0]->address;
    put(writer, writer->leader, first);
    put(writer, writer->leader, body->address);
    for (size_t i = 0; i < writer->count; i++) {
        const instruction_t *at = writer->code[i], *next = i + 1 < writer->count ? writer->code[i + 1] : NULL;
        unsigned kind = at->name->kind;
        uint32_t target, end = instruction_end(at);
        if (kind & (IS_CONDITIONAL | IS_JUMP)) {
            put(writer, writer->leader, end);
            if (instruction_number(at, &target)) {
                put(writer, writer->target, target);
                if (target >= first && target < body->walk->end)
                    put(writer, writer->leader, target);
            }
        }
        if (next && next->address != end && !(kind & (IS_RETURN | IS_JUMP | IS_BREAK | IS_HALT)) && has(writer, writer->member, end)) {
            put(writer, writer->leader, end);
            put(writer, writer->target, end);
        }
    }
}

static bool mark_arms(writer_t *writer, addresses_t *outside)
{
    tracer_t *tracer = writer->tracer;
    size_t before = outside->count;
    writer->arms.count = 0;
    for (size_t i = 0; i < writer->count; i++) {
        const instruction_t *at = writer->code[i];
        uint32_t table;
        if (!(at->name->kind & IS_JUMP) || instruction_number(at, &table))
            continue;
        if (instruction_table(at, &table))
            table_entries(&tracer->view, table, in_code_range, table_limit(&tracer->view, at->address), &tracer->arms);
        if (!instruction_table(at, &table) || !tracer->arms.count) {
            outside->count = before;
            return false;
        }
        for (size_t k = 0; k < tracer->arms.count; k++)
            addresses_add(has(writer, writer->member, tracer->arms.list[k]) ? &writer->arms : outside, tracer->arms.list[k]);
    }
    addresses_sort(&writer->arms);
    for (size_t i = 0; i < writer->arms.count; i++)
        put(writer, writer->leader, writer->arms.list[i]);
    return true;
}

static bool begins(const char *text, const char *beginning)
{
    return !strncmp(text, beginning, strlen(beginning));
}

static bool is_in(const char *name, const char *const *names)
{
    while (*names && strcmp(*names, name))
        names++;
    return *names != NULL;
}

static bool reads_flags(const writer_t *writer)
{
    for (size_t i = 0; i < writer->count && i < FLAG_WINDOW; i++) {
        const char *name = writer->code[i]->name->text;
        if (is_in(name, flag_readers) || begins(name, "set") || begins(name, "cmov") || (*name == 'j' && strcmp(name, "jmp") && strcmp(name, "jecxz") && strcmp(name, "jcxz")))
            return true;
        if (is_in(name, flag_writers) || begins(name, "call") || begins(name, "ret") || begins(name, "jmp"))
            return false;
    }
    return false;
}

static bool calls_setjmp(const writer_t *writer, const instruction_t *at)
{
    const view_t *view = &writer->tracer->view;
    const addresses_t *places = &writer->tracer->program->setjmp;
    uint32_t target;
    if (!(at->name->kind & IS_CALL) || !at->count)
        return false;
    if (instruction_number(at, &target))
        return view_matches(view, target, "\xFF\x25", 2) && addresses_have(places, view_number_or_zero(view, target + 2));
    return is_memory(at->operands) && !at->operands[0].base && !at->operands[0].index && addresses_have(places, (uint32_t)at->operands[0].value);
}

static void refuse_rare_code(const writer_t *writer, const body_t *body)
{
    task_t *task = writer->tracer->task;
    for (size_t i = 0; i < writer->count; i++) {
        const instruction_t *at = writer->code[i], *next = i + 1 < writer->count ? writer->code[i + 1] : NULL;
        uint32_t label, target;
        if (calls_setjmp(writer, at))
            task_unsupported(task, at->address, "a call of setjmp");
        if (next && instruction_is(at, "push") && instruction_number(at, &label) && next->name->kind & IS_JUMP && instruction_number(next, &target)
            && !has(writer, writer->member, target) && (label == body->address || has(writer, writer->leader, label)))
            task_unsupported(task, at->address, "a jump that returns to a pushed address");
    }
}

static int count_members(const writer_t *writer, const addresses_t *addresses)
{
    int count = 0;
    for (size_t i = 0; addresses && i < addresses->count; i++)
        if (has(writer, writer->member, addresses->list[i])) {
            put(writer, writer->leader, addresses->list[i]);
            put(writer, writer->target, addresses->list[i]);
            count++;
        }
    return count;
}

static void write_start(writer_t *writer, const body_t *body, int resumes, int aliases)
{
    lifter_t *lifter = &writer->lifter;
    text_add(&lifter->text, "void %s(void) {\n", body->name);
    for (size_t i = 0; i < sizeof locals / sizeof locals[0]; i++)
        line(lifter, "%s", locals[i]);
    line(lifter, "RECOMP_ENTER(0x%08Xu);", body->address);
    if (reads_flags(writer))
        line(lifter, "RECOMP_FLAGS_IN();   /* the entry reads flags its caller or jumper set */");
    if (resumes) {
        text_add(&lifter->text, "    static const uint32_t _eh_at[] = { ");
        for (size_t i = 0; i < body->resumes->count; i++)
            if (has(writer, writer->member, body->resumes->list[i]))
                text_add(&lifter->text, "0x%08Xu, ", body->resumes->list[i]);
        text_add(&lifter->text, "0 };\n");
        line(lifter, "RECOMP_EH_FRAME(%du, _eh_at);", body->frame_offset);
    }
    if (aliases)
        line(lifter, "if (g_alias_entry) { RECOMP_FLAGS_IN(); _itail_tgt = g_alias_entry; g_alias_entry = 0; goto _ljump; }");
    text_add(&lifter->text, "\n");
    if (writer->code[0]->address != body->address)
        line(lifter, "%s", go(lifter, body->address));
}

static void write_code(writer_t *writer, bool all_labels)
{
    lifter_t *lifter = &writer->lifter;
    for (size_t i = 0; i < writer->count; i++) {
        const instruction_t *at = writer->code[i], *next = i + 1 < writer->count ? writer->code[i + 1] : NULL;
        bool leader = has(writer, writer->leader, at->address), joined = has(writer, writer->target, at->address);
        uint32_t target, end = instruction_end(at);
        if (all_labels || leader)
            text_add(&lifter->text, "L_%08X:\n", at->address);
        if (all_labels || (leader && joined))
            set_flags(lifter, NULL);
        if (at->name->kind & (IS_JUMP | IS_CONDITIONAL) && instruction_number(at, &target) && target <= at->address && has(writer, writer->member, target))
            line(lifter, "RECOMP_BACKEDGE();");
        lift(lifter, at, leader || joined);
        if (!next || next->address == end || at->name->kind & (IS_RETURN | IS_JUMP | IS_BREAK | IS_HALT))
            continue;
        if (has(writer, writer->member, end))
            line(lifter, "%s /* falls through past a gap */", go(lifter, end));
        else
            line(lifter, "RECOMP_ITAIL(0x%08Xu); %s /* falls through past a gap */", end, lifter->leave);
    }
    const instruction_t *last = writer->code[writer->count - 1];
    if (!(last->name->kind & (IS_RETURN | IS_JUMP | IS_BREAK | IS_HALT)))
        line(lifter, "RECOMP_ITAIL(0x%08Xu); %s /* falls through */", instruction_end(last), lifter->leave);
    else if (!(last->name->kind & IS_RETURN))
        line(lifter, "%s /* end of function */", lifter->leave);
}

static void write_dispatch(writer_t *writer, const body_t *body, bool all_labels)
{
    lifter_t *lifter = &writer->lifter;
    text_add(&lifter->text, "  _ljump:\n");
    line(lifter, "switch (_itail_tgt) {");
    for (size_t i = 0; i < writer->count; i++) {
        uint32_t address = writer->code[i]->address;
        bool arm = lifter->far_jumps && (all_labels || addresses_have(&writer->arms, address));
        if (!arm && !(body->resumes && addresses_have(body->resumes, address)) && !(body->aliases && addresses_have(body->aliases, address)))
            continue;
        addresses_add(&writer->cases, address);
        line(lifter, "  case 0x%08Xu: goto L_%08X;", address, address);
    }
    line(lifter, "  default: RECOMP_ITAIL(_itail_tgt); %s", lifter->leave);
    line(lifter, "}");
}

static bool is_rounded(const char *text, const char *end, const char **rounding)
{
    static const char popping[] = "{ double _v = fp_pop(); ", result[] = "_ST(0) = ", rounds[] = "FP_PC";
    while (text < end && *text == ' ')
        text++;
    if (begins(text, popping))
        text += sizeof popping - 1;
    if (!begins(text, result))
        return false;
    *rounding = text + sizeof result - 1;
    if (!begins(*rounding, rounds) || (*rounding)[5] != '(')
        return false;
    for (const char *at = *rounding; at + 1 < end; at++)
        if (at[0] == ')' && at[1] == ';' && (begins(at + 2, " /*") || begins(at + 2, " } /*")))
            return true;
    return false;
}

static bool is_store(const char *text)
{
    while (*text == ' ')
        text++;
    return begins(text, "{ float _v = (float)fp_pop(); *(float*)ADDR(");
}

static bool is_word_letter(char letter)
{
    return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') || (letter >= '0' && letter <= '9') || letter == '_';
}

static bool ends_line(const char *at, const char *end)
{
    at++;
    while (at < end && *at == ' ')
        at++;
    return at == end || begins(at, "/*");
}

static bool is_not_between(const char *text, const char *end)
{
    static const char *const marks[] = {"_ST(", "fp_", "goto", "return", "sub_", "CALL", "switch"};
    if (*text == '}')
        return true;
    for (const char *at = text; at < end; at++) {
        if (*at == ':' && ends_line(at, end))
            return true;
        if (begins(at, "if") && (at == text || !is_word_letter(at[-1])) && !is_word_letter(at[2]))
            return true;
        for (size_t i = 0; i < sizeof marks / sizeof marks[0]; i++)
            if (*at == *marks[i] && begins(at, marks[i]))
                return true;
    }
    return false;
}

static void round_once(text_t *text)
{
    char *to = text->data, *end = text->data + text->size;
    for (char *from = text->data; from < end;) {
        char *next = memchr(from, '\n', (size_t)(end - from));
        const char *rounding;
        size_t length = (size_t)(next - from) + 1;
        if (is_rounded(from, next, &rounding)) {
            const char *following = next + 1;
            while (following < end && !is_not_between(following, strchr(following, '\n')))
                following = strchr(following, '\n') + 1;
            if (following < end && is_store(following)) {
                size_t before = (size_t)(rounding - from);
                memmove(to, from, before);
                memmove(to + before, rounding + 5, length - before - 5);
                to += length - 5;
                from = next + 1;
                continue;
            }
        }
        memmove(to, from, length);
        to += length;
        from = next + 1;
    }
    *to = 0;
    text->size = (size_t)(to - text->data);
}

static void write_missing_labels(writer_t *writer, bool all_labels)
{
    lifter_t *lifter = &writer->lifter;
    addresses_sort(&lifter->jumps);
    for (size_t i = 0; i < lifter->jumps.count; i++) {
        uint32_t target = lifter->jumps.list[i];
        if (!has(writer, writer->member, target) || (!all_labels && !has(writer, writer->leader, target)))
            line(lifter, "L_%08X: RECOMP_ITAIL(0x%08Xu); %s", target, target, lifter->leave);
    }
}

void write_body(writer_t *writer, const body_t *body, addresses_t *outside)
{
    lifter_t *lifter = &writer->lifter;
    lifter->text.size = 0;
    lifter->jumps.count = writer->cases.count = 0;
    lifter->far_jumps = 0;
    lifter->flags = NULL;
    collect(writer, body->walk);
    if (!writer->count)
        task_stop(writer->tracer->task, "0x%08X: nothing to translate", (unsigned)body->address);
    mark_leaders(writer, body);
    bool all_labels = !mark_arms(writer, outside);
    refuse_rare_code(writer, body);
    int resumes = count_members(writer, body->resumes), aliases = count_members(writer, body->aliases);
    lifter->leave = resumes ? LEAVE_FRAME : LEAVE;
    write_start(writer, body, resumes, aliases);
    write_code(writer, all_labels);
    if (lifter->far_jumps || resumes || aliases)
        write_dispatch(writer, body, all_labels);
    write_missing_labels(writer, all_labels);
    line(lifter, "%sRECOMP_REGS_OUT();", resumes ? "RECOMP_EH_LEAVE(); " : "");
    text_add(&lifter->text, "}\n");
    round_once(&lifter->text);
}

void write_alias(writer_t *writer, uint32_t address, const char *host)
{
    writer->lifter.text.size = 0;
    text_add(&writer->lifter.text, "void sub_%08X(void) { g_alias_entry = 0x%08Xu; %s(); }\n", address, address, host);
}
