// From pcrecomp by sp00nz, https://github.com/sp00nznet/pcrecomp, copyright (c) 2026 sp00nz
// License: MIT. Translated from Python to C and changed for this project on 2026-12-27.
#include "tracer.h"

#include <string.h>

#define REACH 0x40000u
#define REACH_BACK 0x100u
#define MOST_ARMS 1024
#define MOST_ARMS_BACK 128
#define CHAIN 8
#define INT3 0xCC

typedef struct {
    tracer_t *tracer;
    walk_t *walk;
    uint32_t start, low, high, top;
    bool clean;
    addresses_t behind, called;
} path_t;

typedef struct {
    const uint8_t *data;
    size_t size;
    uint32_t start;
} area_t;

void tracer_open(tracer_t *tracer, const program_t *program)
{
    task_t *task = program->task;
    size_t size = program->code.end - program->code.start;
    *tracer = (tracer_t){.program = program, .task = task, .view = {program, true}, .range = program->code,
        .pending = {.task = task}, .held = {.task = task}, .arms = {.task = task}};
    decoder_open(&tracer->decoder, tracer->view);
    tracer->starts = task_take(task, size, sizeof *tracer->starts);
    tracer->seen = task_take(task, size, sizeof *tracer->seen);
}

static bool is_start(const tracer_t *tracer, uint32_t address)
{
    return in_code_range(tracer->program, address) && tracer->starts[address - tracer->range.start];
}

static bool was_seen(const tracer_t *tracer, uint32_t address)
{
    return in_code_range(tracer->program, address) && tracer->seen[address - tracer->range.start] == tracer->stamp;
}

static uint8_t byte_before(const tracer_t *tracer, uint32_t address)
{
    size_t size;
    const uint8_t *byte = view_read(&tracer->view, (address > tracer->range.start ? address : tracer->range.end) - 1, 1, &size);
    return size ? *byte : 0;
}

static area_t area_of_table(const tracer_t *tracer, uint32_t table)
{
    area_t area = {.start = in_code_range(tracer->program, table) ? tracer->range.start : table - 64};
    area.data = view_read(&tracer->view, area.start, in_code_range(tracer->program, table) ? tracer->range.end - tracer->range.start : 64 + 4 * MOST_ARMS, &area.size);
    return area;
}

static void read_arms(const path_t *path, const operand_t *operand, addresses_t *arms)
{
    bool by_code = operand->segment == X86_REG_CS && operand->base && !operand->index;
    arms->count = 0;
    if (operand->type != X86_OP_MEM || (!by_code && (operand->base || !operand->index || operand->scale != 4)))
        return;
    uint32_t table = (uint32_t)operand->value;
    area_t area = area_of_table(path->tracer, table);
    int64_t base = (int64_t)table - area.start, at = base;
    if (area.size <= 64 && !in_code_range(path->tracer->program, table))
        return;
    for (int i = 0; at + 4 <= (int64_t)area.size && arms->count < MOST_ARMS; at += 4, i++) {
        uint32_t arm = number_at(area.data + at);
        if (arm >= path->start && arm < path->high)
            addresses_add(arms, arm);
        else if (arms->count || i >= 3)
            break;
    }
    uint32_t end = area.start + (uint32_t)at;
    for (at = base - 4; at >= 0 && base - at <= MOST_ARMS_BACK * 4; at -= 4) {
        uint32_t arm = number_at(area.data + at), place = area.start + (uint32_t)at;
        if (arm < path->start || arm >= path->high || (place <= arm && arm < end))
            break;
        addresses_add(arms, arm);
    }
}

static bool changes(const instruction_t *instruction, const char *name, unsigned reg)
{
    return instruction && instruction_is(instruction, name) && instruction->count && instruction->operands[0].type == X86_OP_REG && instruction->operands[0].base == reg;
}

static void refuse_computed_jump(const path_t *path, const instruction_t *jump, const instruction_t *last, const instruction_t *before)
{
    if (jump->count && jump->operands[0].type == X86_OP_REG && changes(last, "add", jump->operands[0].base) && last->operands[1].type == X86_OP_IMM
        && changes(before, "neg", jump->operands[0].base))
        task_unsupported(path->tracer->task, jump->address, "a jump to a computed address");
}

static void follow_jump(path_t *path, const instruction_t *jump, bool direct, uint32_t target, const instruction_t *last, const instruction_t *before)
{
    tracer_t *tracer = path->tracer;
    if (direct) {
        path->clean |= target < path->low || target >= path->high || is_start(tracer, target);
        return;
    }
    if (jump->count)
        read_arms(path, jump->operands, &tracer->arms);
    if (!jump->count || !tracer->arms.count) {
        refuse_computed_jump(path, jump, last, before);
        path->clean = true;
        return;
    }
    for (size_t i = 0; i < tracer->arms.count; i++)
        addresses_add(is_start(tracer, tracer->arms.list[i]) ? &tracer->held : &tracer->pending, tracer->arms.list[i]);
}

static void follow_branch(path_t *path, uint32_t target)
{
    tracer_t *tracer = path->tracer;
    bool start = is_start(tracer, target);
    if (target < path->start && !start)
        addresses_add(&path->behind, target);
    if (target > path->start && target < path->high)
        addresses_add(start ? &tracer->held : &tracer->pending, target);
    else if (target >= path->low && target < path->start && !start && byte_before(tracer, target) == INT3)
        addresses_add(&tracer->pending, target);
}

static void trace_line(path_t *path, uint32_t at)
{
    tracer_t *tracer = path->tracer;
    const instruction_t *instruction, *last = NULL, *before = NULL;
    for (; (instruction = decode(&tracer->decoder, at, path->high)) != NULL; before = last, last = instruction, at = instruction_end(instruction)) {
        unsigned kind = instruction->name->kind;
        uint32_t target = 0;
        bool direct = instruction_number(instruction, &target);
        if (was_seen(tracer, at))
            return;
        if (last && last->name->kind & IS_CALL && is_start(tracer, at)) {
            path->clean = true;
            return;
        }
        tracer->seen[at - tracer->range.start] = tracer->stamp;
        addresses_add(&path->walk->reached, at);
        if (instruction_end(instruction) > path->top)
            path->top = instruction_end(instruction);
        if (kind & (IS_RETURN | IS_BREAK | IS_HALT) || instruction_is(instruction, "iret")) {
            path->clean = true;
            return;
        }
        if (kind & IS_CALL && direct)
            addresses_add(&path->called, target);
        if (kind & (IS_JUMP | IS_CONDITIONAL) && direct)
            follow_branch(path, target);
        if (kind & IS_JUMP) {
            follow_jump(path, instruction, direct, target, last, before);
            return;
        }
    }
}

static bool release_held(path_t *path)
{
    tracer_t *tracer = path->tracer;
    size_t kept = 0;
    for (size_t i = 0; i < tracer->held.count; i++) {
        uint32_t address = tracer->held.list[i];
        if (address < path->top && !was_seen(tracer, address))
            addresses_add(&tracer->pending, address);
        else if (address >= path->top)
            tracer->held.list[kept++] = address;
    }
    tracer->held.count = kept;
    return tracer->pending.count;
}

static void trace_paths(path_t *path, uint32_t start)
{
    tracer_t *tracer = path->tracer;
    path->start = path->top = start;
    path->low = start - tracer->range.start < REACH_BACK ? tracer->range.start : start - REACH_BACK;
    path->high = tracer->range.end - start < REACH ? tracer->range.end : start + REACH;
    tracer->pending.count = tracer->held.count = 0;
    addresses_add(&tracer->pending, start);
    do {
        while (tracer->pending.count) {
            uint32_t at = tracer->pending.list[--tracer->pending.count];
            if (at >= path->low && at < path->high)
                trace_line(path, at);
        }
    } while (release_held(path));
    if (path->top > path->walk->end)
        path->walk->end = path->top;
}

static void start_path(path_t *path, tracer_t *tracer, walk_t *walk)
{
    *walk = (walk_t){.reached = {.task = tracer->task}, .outside = {.task = tracer->task}};
    *path = (path_t){.tracer = tracer, .walk = walk, .behind = {.task = tracer->task}, .called = {.task = tracer->task}};
    tracer->stamp++;
}

walk_t trace(tracer_t *tracer, uint32_t start, const addresses_t *more)
{
    walk_t walk;
    path_t path;
    start_path(&path, tracer, &walk);
    trace_paths(&path, start);
    walk.clean = path.clean;
    for (size_t i = 0; more && i < more->count; i++)
        if (in_code_range(tracer->program, more->list[i]))
            trace_paths(&path, more->list[i]);
    for (size_t i = 0; i < path.behind.count; i++)
        if (!was_seen(tracer, path.behind.list[i]))
            addresses_add(&walk.outside, path.behind.list[i]);
    for (size_t i = 0; i < path.called.count; i++)
        addresses_add(&walk.outside, path.called.list[i]);
    addresses_sort(&walk.reached);
    addresses_give(&path.behind);
    addresses_give(&path.called);
    return walk;
}

void trace_give(walk_t *walk)
{
    addresses_give(&walk->reached);
    addresses_give(&walk->outside);
}

static bool reaches(tracer_t *tracer, walk_t *walks, const addresses_t *starts, size_t number, uint32_t address)
{
    walk_t *walk = &walks[number];
    if (!walk->end) {
        *walk = trace(tracer, starts->list[number], NULL);
        addresses_give(&walk->outside);
    }
    return addresses_have(&walk->reached, address);
}

static bool is_split(tracer_t *tracer, walk_t *walks, const addresses_t *starts, size_t number, const addresses_t *behind)
{
    uint32_t start = starts->list[number];
    size_t first = number < CHAIN ? 0 : number - CHAIN;
    for (size_t i = 0; i < behind->count; i++) {
        uint32_t target = behind->list[i];
        if (target <= tracer->range.start || target >= start || byte_before(tracer, target) == INT3)
            continue;
        if (starts->list[number - 1] <= target)
            return true;
        for (size_t k = first; k < number; k++)
            if (starts->list[k] <= target && reaches(tracer, walks, starts, k, target))
                return true;
    }
    return false;
}

void find_splits(tracer_t *tracer, const addresses_t *starts, addresses_t *splits)
{
    walk_t *walks = task_take(tracer->task, starts->count, sizeof *walks);
    for (size_t i = 1; i < starts->count; i++) {
        walk_t walk;
        path_t path;
        start_path(&path, tracer, &walk);
        trace_paths(&path, starts->list[i]);
        if (is_split(tracer, walks, starts, i, &path.behind))
            addresses_add(splits, starts->list[i]);
        addresses_give(&path.behind);
        addresses_give(&path.called);
        trace_give(&walk);
        if (i >= CHAIN)
            trace_give(&walks[i - CHAIN]);
    }
    for (size_t i = 0; i < starts->count; i++)
        trace_give(&walks[i]);
    task_give(tracer->task, walks);
}
