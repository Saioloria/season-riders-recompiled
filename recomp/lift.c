// From pcrecomp by sp00nz, https://github.com/sp00nznet/pcrecomp, copyright (c) 2026 sp00nz
// License: MIT. Translated from Python to C and changed for this project on 2026-12-27.
#include "lift.h"

#include <string.h>

typedef struct {
    unsigned reg;
    const char *name, *value, *assignment;
} register_t;

typedef struct {
    const char *suffix, *compare, *test, *code;
} condition_t;

typedef struct {
    const char *setter, *kind, *sign, *note;
} setter_t;

static const register_t registers[] = {
    {X86_REG_EAX, "eax", "eax", "eax = %s"}, {X86_REG_ECX, "ecx", "ecx", "ecx = %s"}, {X86_REG_EDX, "edx", "edx", "edx = %s"},
    {X86_REG_EBX, "ebx", "ebx", "ebx = %s"}, {X86_REG_ESP, "esp", "esp", "esp = %s"}, {X86_REG_EBP, "ebp", "ebp", "ebp = %s"},
    {X86_REG_ESI, "esi", "esi", "esi = %s"}, {X86_REG_EDI, "edi", "edi", "edi = %s"},
    {X86_REG_AX, "eax", "LO16(eax)", "SET_LO16(eax, %s)"}, {X86_REG_CX, "ecx", "LO16(ecx)", "SET_LO16(ecx, %s)"},
    {X86_REG_DX, "edx", "LO16(edx)", "SET_LO16(edx, %s)"}, {X86_REG_BX, "ebx", "LO16(ebx)", "SET_LO16(ebx, %s)"},
    {X86_REG_SP, "esp", "LO16(esp)", "SET_LO16(esp, %s)"}, {X86_REG_BP, "ebp", "LO16(ebp)", "SET_LO16(ebp, %s)"},
    {X86_REG_SI, "esi", "LO16(esi)", "SET_LO16(esi, %s)"}, {X86_REG_DI, "edi", "LO16(edi)", "SET_LO16(edi, %s)"},
    {X86_REG_AL, "eax", "LO8(eax)", "SET_LO8(eax, %s)"}, {X86_REG_CL, "ecx", "LO8(ecx)", "SET_LO8(ecx, %s)"},
    {X86_REG_DL, "edx", "LO8(edx)", "SET_LO8(edx, %s)"}, {X86_REG_BL, "ebx", "LO8(ebx)", "SET_LO8(ebx, %s)"},
    {X86_REG_AH, "eax", "HI8(eax)", "SET_HI8(eax, %s)"}, {X86_REG_CH, "ecx", "HI8(ecx)", "SET_HI8(ecx, %s)"},
    {X86_REG_DH, "edx", "HI8(edx)", "SET_HI8(edx, %s)"}, {X86_REG_BH, "ebx", "HI8(ebx)", "SET_HI8(ebx, %s)"},
    {X86_REG_CS, "_seg_cs", "_seg_cs", "(void)(%s) /* seg reg write */"}, {X86_REG_DS, "_seg_ds", "_seg_ds", "(void)(%s) /* seg reg write */"},
    {X86_REG_ES, "_seg_es", "_seg_es", "(void)(%s) /* seg reg write */"}, {X86_REG_SS, "_seg_ss", "_seg_ss", "(void)(%s) /* seg reg write */"},
    {X86_REG_FS, "_seg_fs", "_seg_fs", NULL}, {X86_REG_GS, "_seg_gs", "_seg_gs", NULL},
};

static const condition_t conditions[] = {
    {"e", "CMP_EQ", "TEST_Z", "CC_E"}, {"ne", "CMP_NE", "TEST_NZ", "CC_NE"},
    {"a", "CMP_A", "TEST_NZ", "CC_A"}, {"ae", "CMP_AE", NULL, "CC_AE"}, {"b", "CMP_B", NULL, "CC_B"}, {"be", "CMP_BE", "TEST_Z", "CC_BE"},
    {"g", "CMP_G", "TEST_G", "CC_G"}, {"ge", "CMP_GE", "TEST_NS", "CC_GE"}, {"l", "CMP_L", "TEST_S", "CC_L"}, {"le", "CMP_LE", "TEST_LE", "CC_LE"},
    {"s", "CMP_S", "TEST_S", "CC_S"}, {"ns", "CMP_NS", "TEST_NS", "CC_NS"}, {"o", "CMP_O", "CMP_O", "CC_O"}, {"no", "CMP_NO", "CMP_NO", "CC_NO"},
    {"p", "CMP_P", "CMP_P", "CC_P"}, {"np", "CMP_NP", "CMP_NP", "CC_NP"},
};

static const setter_t setters[] = {
    {"cmp", "FK_CMP", "-", ""}, {"sub", "FK_CMP", "-", "/* sub result */ "}, {"dec", "FK_DEC", "-", "/* dec result */ "},
    {"add", "FK_ADD", "+", "/* add result */ "}, {"inc", "FK_INC", "+", "/* inc result */ "},
    {"test", "FK_TEST", "&", ""}, {"and", "FK_TEST", "&", ""}, {"or", "FK_TEST", "&", ""}, {"xor", "FK_TEST", "&", ""},
    {"bt", "FK_BT", NULL, "/* bt */ "}, {"eflags", "FK_EFLAGS", NULL, ""},
};

static bool same(const char *a, const char *b)
{
    return !strcmp(a, b);
}

_Noreturn void refuse(lifter_t *lifter, const instruction_t *at)
{
    task_unsupported(lifter->task, at->address, say(lifter, "unknown instruction %s %s", at->name->text, at->text));
}

void line(lifter_t *lifter, const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    text_add_bytes(&lifter->text, "    ", 4);
    text_add_list(&lifter->text, format, arguments);
    text_add_bytes(&lifter->text, "\n", 1);
    va_end(arguments);
}

static const register_t *find_register(lifter_t *lifter, unsigned reg)
{
    for (size_t i = 0; i < sizeof registers / sizeof registers[0]; i++)
        if (registers[i].reg == reg)
            return &registers[i];
    task_stop(lifter->task, "unknown register %d in %s. Only the Python translator handles this", (int)reg, lifter->comment);
}

const char *register_name(lifter_t *lifter, unsigned reg)
{
    return find_register(lifter, reg)->name;
}

int bits_of(const operand_t *operand)
{
    return (operand->size ? operand->size : 4) * 8;
}

bool is_register(const operand_t *operand)
{
    return operand->type == X86_OP_REG;
}

bool is_memory(const operand_t *operand)
{
    return operand->type == X86_OP_MEM;
}

bool is_number(const operand_t *operand)
{
    return operand->type == X86_OP_IMM;
}

bool same_register(const instruction_t *at)
{
    return is_register(&at->operands[0]) && is_register(&at->operands[1]) && at->operands[0].base == at->operands[1].base;
}

static bool is_half(unsigned reg)
{
    return reg == X86_REG_AX || reg == X86_REG_CX || reg == X86_REG_DX || reg == X86_REG_BX || reg == X86_REG_SP || reg == X86_REG_BP || reg == X86_REG_SI
        || reg == X86_REG_DI;
}

const char *offset_of(lifter_t *lifter, const operand_t *operand)
{
    const char *base = operand->base ? register_name(lifter, operand->base) : "", *index = "", *offset = "";
    if (operand->index)
        index = say(lifter, operand->scale > 1 ? "%s%s * %d" : "%s%s", *base ? " + " : "", register_name(lifter, operand->index), operand->scale);
    if (operand->value)
        offset = say(lifter, operand->value > 0 ? "%s0x%X" : "%s(-0x%X)", *base || *index ? " + " : "",
            (unsigned)(operand->value > 0 ? operand->value : -operand->value));
    return say(lifter, is_half(operand->base) || is_half(operand->index) ? "(uint16_t)(%s%s%s%s)" : "%s%s%s%s", base, index, offset,
        *base || *index || *offset ? "" : "0");
}

const char *address_of(lifter_t *lifter, const operand_t *operand)
{
    const char *offset = offset_of(lifter, operand);
    if (operand->segment == X86_REG_FS)
        return say(lifter, "FS_BASE + (%s)", offset);
    return operand->segment == X86_REG_GS ? say(lifter, "GS_BASE + (%s)", offset) : offset;
}

const char *value_of(lifter_t *lifter, const operand_t *operand)
{
    if (is_register(operand))
        return find_register(lifter, operand->base)->value;
    if (is_number(operand)) {
        unsigned value = (uint32_t)operand->value;
        return say(lifter, value > 0xFFFF ? "0x%08Xu" : value > 9 ? "0x%Xu" : "%d", value);
    }
    if (!is_memory(operand))
        task_stop(lifter->task, "unknown operand in %s. Only the Python translator handles this", lifter->comment);
    int bits = operand->size == 1 || operand->size == 2 || operand->size == 8 ? operand->size * 8 : 32;
    return say(lifter, "MEM%d(%s)", bits, address_of(lifter, operand));
}

const char *assign(lifter_t *lifter, const operand_t *operand, const char *value)
{
    if (is_register(operand)) {
        const char *assignment = find_register(lifter, operand->base)->assignment;
        return assignment ? say(lifter, assignment, value) : say(lifter, "(void)(%s) /* unknown reg %d */", value, operand->base);
    }
    if (!is_memory(operand))
        task_stop(lifter->task, "unknown operand in %s. Only the Python translator handles this", lifter->comment);
    const char *place = value_of(lifter, operand);
    if (operand->size == 1 || operand->size == 2)
        return say(lifter, "%s = (uint%d_t)(%s)", place, operand->size * 8, value);
    return say(lifter, "%s = %s", place, value);
}

void capture(lifter_t *lifter, const char *a, const char *b, int width)
{
    lifter->written++;
    lifter->width = lifter->own_width = width;
    if (width >= 32)
        line(lifter, "_flag_a = (uint32_t)(%s); _flag_b = (uint32_t)(%s);", a, b);
    else
        line(lifter, "_flag_a = (uint32_t)(%s) << %d; _flag_b = (uint32_t)(%s) << %d;", a, 32 - width, b, 32 - width);
}

void set_flags(lifter_t *lifter, const char *setter)
{
    lifter->flags = setter;
}

static const setter_t *find_setter(const char *name)
{
    size_t i = 0;
    while (i + 1 < sizeof setters / sizeof setters[0] && strcmp(setters[i].setter, name))
        i++;
    return &setters[i];
}

static const char *negate(lifter_t *lifter, bool negated, const char *text)
{
    return negated ? say(lifter, "(!%s)", text) : text;
}

static const char *logic_condition(lifter_t *lifter, const condition_t *wanted)
{
    if (!wanted->test)
        return same(wanted->suffix, "b") ? "0" : "1";
    return say(lifter, "%s(" FLAGS ")", wanted->test);
}

static const char *counted_condition(lifter_t *lifter, const char *setter, const char *suffix)
{
    const char *zero = same(setter, "dec") ? "CMP_EQ(" FLAGS ")" : "recomp_cond(_flag_k, " FLAGS ", CC_E)";
    if (same(suffix, "b"))
        return "(_cf != 0)";
    if (same(suffix, "ae"))
        return "(_cf == 0)";
    return say(lifter, same(suffix, "a") ? "(_cf == 0 && !%s)" : "(_cf != 0 || %s)", zero);
}

const char *condition(lifter_t *lifter, const instruction_t *at, const char *suffix)
{
    const condition_t *wanted = NULL;
    for (size_t i = 0; i < sizeof conditions / sizeof conditions[0]; i++)
        if (same(conditions[i].suffix, suffix))
            wanted = &conditions[i];
    if (!wanted)
        refuse(lifter, at);
    if (!lifter->flags)
        return say(lifter, "recomp_cond_cf(_flag_k, " FLAGS ", %s, _cf)", wanted->code);
    const setter_t *setter = find_setter(lifter->flags);
    bool parity = same(suffix, "p") || same(suffix, "np"), counted = same(setter->setter, "inc") || same(setter->setter, "dec");
    if (counted && (*suffix == 'a' || *suffix == 'b'))
        return counted_condition(lifter, setter->setter, suffix);
    if (parity && setter->sign)
        return negate(lifter, *suffix == 'n', say(lifter, "RECOMP_PF((_flag_a %s _flag_b), %d)", setter->sign, lifter->width < 32 ? 32 - lifter->width : 0));
    if (same(setter->setter, "eflags")) {
        if (parity)
            return negate(lifter, *suffix == 'n', "((_flag_a >> 2) & 1u)");
        return say(lifter, "recomp_cond(FK_EFLAGS, _flag_a, 0, %s)", wanted->code);
    }
    if (same(setter->kind, "FK_TEST"))
        return logic_condition(lifter, wanted);
    if (same(setter->sign ? setter->sign : "", "+"))
        return say(lifter, "%srecomp_cond(_flag_k, " FLAGS ", %s)", setter->note, wanted->code);
    if (same(setter->setter, "bt") && (same(suffix, "b") || same(suffix, "ae")))
        return negate(lifter, *suffix == 'a', "BT_CF(" FLAGS ")");
    return say(lifter, "%s%s(" FLAGS ")", setter->note, wanted->compare);
}

const char *go(lifter_t *lifter, uint32_t target)
{
    addresses_add(&lifter->jumps, target);
    return say(lifter, "goto L_%08X;", target);
}

void jump_far(lifter_t *lifter, const char *target)
{
    lifter->far_jumps++;
    line(lifter, "{ _itail_tgt = (uint32_t)(%s); goto _ljump; }", target);
}

static rule_function_t find_rule(const rule_t *rules, const char *name)
{
    while (rules->name && strcmp(rules->name, name))
        rules++;
    return rules->lift;
}

static rule_function_t rule_for(lifter_t *lifter, const instruction_t *at)
{
    const mnemonic_t *name = at->name;
    if (name->number >= lifter->rule_count) {
        lifter->rules = task_resize(lifter->task, lifter->rules, (size_t)name->number + 1, sizeof *lifter->rules);
        lifter->rule_count = name->number + 1;
    }
    rule_function_t *rule = &lifter->rules[name->number];
    if (*rule)
        return *rule;
    bool prefixed = name->last != name->text;
    *rule = find_rule(string_rules, name->last);
    if (!*rule && (!prefixed || name->kind & IS_RETURN))
        *rule = find_rule(integer_rules, name->last);
    if (!*rule && !prefixed)
        *rule = find_rule(x87_rules, name->last);
    if (!*rule)
        refuse(lifter, at);
    return *rule;
}

void lifter_open(lifter_t *lifter, const program_t *program, const bool *lifted)
{
    task_t *task = program->task;
    *lifter = (lifter_t){.task = task, .program = program, .text = {.task = task}, .jumps = {.task = task}, .lifted = lifted, .width = 32};
    pool_start(&lifter->pool, task);
}

static bool keeps_push(const lifter_t *lifter, const instruction_t *at)
{
    if (instruction_is(at, "push"))
        return true;
    if (!lifter->pushed || (!instruction_is(at, "mov") && !instruction_is(at, "movzx")))
        return false;
    unsigned reg = is_register(&at->operands[0]) ? at->operands[0].base : 0;
    return reg != X86_REG_ESP && reg != X86_REG_SP && reg != X86_REG_EBP;
}

void lift(lifter_t *lifter, const instruction_t *at, bool joined)
{
    int written = lifter->written;
    pool_clear(&lifter->pool);
    if (joined)
        lifter->pushed = false;
    lifter->own_width = 32;
    lifter->comment = say(lifter, "/* 0x%08X: %s %s */", at->address, at->name->text, at->text);
    if (!lift_vector(lifter, at))
        rule_for(lifter, at)(lifter, at);
    lifter->pushed = keeps_push(lifter, at);
    if (lifter->written == written || !lifter->flags)
        return;
    const char *kind = find_setter(lifter->flags)->kind;
    if (lifter->own_width < 32)
        line(lifter, "_flag_k = FK_NARROW(%s, %d);", kind, 32 - lifter->own_width);
    else
        line(lifter, "_flag_k = %s;", kind);
}
