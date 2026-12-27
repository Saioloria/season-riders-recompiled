// From pcrecomp by sp00nz, https://github.com/sp00nznet/pcrecomp, copyright (c) 2026 sp00nz
// License: MIT. Translated from Python to C and changed for this project on 2026-12-27.
#include "frames.h"

#include <string.h>

#define SEEN 48
#define PROLOGUE 12
#define FUNCLET 0x800
#define STUB 40
#define MOST_TRIES 4096
#define MOST_CATCHES 256
#define MOST_SCOPES 256
#define LEAST_SCOPES 64
#define HIGHEST_LEVEL 0x10000
#define FROM_EAX 5
#define NONE 0xFFFFFFFFu

typedef struct {
    tracer_t *tracer;
    const instruction_t *list[SEEN];
    int count;
    addresses_t *resumes;
} frame_t;

typedef struct {
    int32_t low, high, catch_high;
    addresses_t funclets;
} try_t;

static uint32_t need_number(const tracer_t *tracer, uint32_t address)
{
    uint32_t number;
    if (!view_number(&tracer->view, address, &number))
        task_stop(tracer->task, "0x%08X: the exception tables point outside of the program", (unsigned)address);
    return number;
}

static bool constant(const char *text, uint32_t *value)
{
    int64_t number;
    if (!text_number(text, &number))
        return false;
    *value = (uint32_t)number;
    return true;
}

static bool starts(const char *text, const char *beginning)
{
    return !strncmp(text, beginning, strlen(beginning));
}

static bool is(const frame_t *frame, int number, const char *name, const char *text)
{
    return number < frame->count && instruction_is(frame->list[number], name) && (!text || !strcmp(frame->list[number]->text, text));
}

static bool find_info(const tracer_t *tracer, uint32_t handler, uint32_t *info)
{
    size_t size;
    const uint8_t *stub = view_read(&tracer->view, handler, STUB + 7, &size);
    for (size_t i = 0; i + 6 < size && i < STUB; i++) {
        if (stub[i] != 0xB8 || (stub[i + 5] != 0xE9 && (stub[i + 5] != 0xFF || stub[i + 6] != 0x25)))
            continue;
        *info = number_at(stub + i + 1);
        uint32_t magic = view_number_or_zero(&tracer->view, *info);
        if (magic >= 0x19930520 && magic <= 0x19930522)
            return true;
    }
    return false;
}

static bool eax_after(const instruction_t *instruction, bool known, uint32_t *eax)
{
    if (!instruction_is(instruction, "mov"))
        return false;
    if (starts(instruction->text, "eax, 0x"))
        return constant(instruction->text + FROM_EAX, eax);
    return known && (starts(instruction->text, "dword ptr [") || starts(instruction->text, "byte ptr [") || starts(instruction->text, "word ptr ["));
}

static void add_returns(frame_t *frame, uint32_t funclet)
{
    decoder_t *decoder = &frame->tracer->decoder;
    const instruction_t *instruction;
    bool known = false;
    uint32_t eax = 0;
    for (uint32_t at = funclet; (instruction = decode(decoder, at, funclet + FUNCLET)) != NULL; at = instruction_end(instruction)) {
        if (known && instruction_is(instruction, "ret"))
            addresses_add(frame->resumes, eax);
        known = eax_after(instruction, known, &eax);
        if (instruction->name->kind & IS_BREAK)
            return;
    }
}

static void refuse_inner_returns(frame_t *frame, uint32_t funclet)
{
    task_t *task = frame->tracer->task;
    addresses_t seen = {.task = task}, pending = {.task = task};
    addresses_add(&pending, funclet);
    while (pending.count) {
        uint32_t at = pending.list[--pending.count], eax = 0, target = 0;
        bool known = false;
        while (!addresses_have(&seen, at)) {
            const instruction_t *instruction = decode(&frame->tracer->decoder, at, at + 15);
            addresses_add(&seen, at);
            addresses_sort(&seen);
            if (!instruction || instruction->name->kind & IS_BREAK)
                break;
            if (instruction_is(instruction, "ret")) {
                if (known)
                    task_unsupported(task, funclet, "a catch block with a try block of its own");
                break;
            }
            known = eax_after(instruction, known, &eax);
            bool direct = instruction->name->text[0] == 'j' && constant(instruction->text, &target);
            if (instruction->name->kind & IS_JUMP) {
                if (!direct)
                    break;
                at = target;
                continue;
            }
            if (direct)
                addresses_add(&pending, target);
            at = instruction_end(instruction);
        }
    }
    addresses_give(&seen);
    addresses_give(&pending);
}

static void check_inner_tries(frame_t *frame, const try_t *tries, uint32_t count, const try_t *own)
{
    for (uint32_t i = 0; i < count; i++) {
        if (tries[i].high >= own->low || own->high > tries[i].catch_high || !tries[i].funclets.count)
            continue;
        for (size_t k = 0; k < own->funclets.count; k++)
            refuse_inner_returns(frame, own->funclets.list[k]);
        return;
    }
}

static void add_continuations(frame_t *frame, uint32_t info)
{
    tracer_t *tracer = frame->tracer;
    uint32_t count = need_number(tracer, info + 12), table = need_number(tracer, info + 16);
    count = count < MOST_TRIES ? count : MOST_TRIES;
    try_t *tries = task_take(tracer->task, count, sizeof *tries);
    for (uint32_t i = 0; i < count; i++, table += 20) {
        uint32_t catches = need_number(tracer, table + 12), handlers = need_number(tracer, table + 16);
        tries[i] = (try_t){(int32_t)need_number(tracer, table), (int32_t)need_number(tracer, table + 4), (int32_t)need_number(tracer, table + 8), {.task = tracer->task}};
        for (uint32_t k = 0; (int32_t)k < (int32_t)catches && k < MOST_CATCHES; k++)
            addresses_add(&tries[i].funclets, need_number(tracer, handlers + 16 * k + 12));
    }
    for (uint32_t i = 0; i < count; i++) {
        for (size_t k = 0; k < tries[i].funclets.count; k++)
            add_returns(frame, tries[i].funclets.list[k]);
        check_inner_tries(frame, tries, count, &tries[i]);
    }
    for (uint32_t i = 0; i < count; i++)
        addresses_give(&tries[i].funclets);
    task_give(tracer->task, tries);
}

static int count_levels(const frame_t *frame)
{
    int64_t top = -1, level;
    for (int i = 0; i < frame->count; i++) {
        const char *text = frame->list[i]->text;
        if (is(frame, i, "mov", NULL) && starts(text, "dword ptr [ebp - 4], ") && text_number(strrchr(text, ' ') + 1, &level) && level >= 0 && level < HIGHEST_LEVEL && level > top)
            top = level;
    }
    return (int)top + 1;
}

static void add_scopes(frame_t *frame, uint32_t table)
{
    const view_t *view = &frame->tracer->view;
    int levels = count_levels(frame);
    levels = levels < LEAST_SCOPES ? LEAST_SCOPES : levels > MOST_SCOPES ? MOST_SCOPES : levels;
    for (uint32_t i = 0; i < (uint32_t)levels; i++) {
        uint32_t enclosing, filter, handler;
        if (!view_number(view, table + 12 * i, &enclosing) || !view_number(view, table + 12 * i + 4, &filter) || !view_number(view, table + 12 * i + 8, &handler)
            || (enclosing != NONE && enclosing >= i) || !handler || filter == NONE)
            return;
        if (filter)
            addresses_add(frame->resumes, handler);
    }
}

static bool installs_frame(const frame_t *frame, int from)
{
    for (int i = from; i < frame->count; i++)
        if (is(frame, i, "mov", "dword ptr fs:[0], eax") || is(frame, i, "mov", "dword ptr fs:[0], esp"))
            return true;
    return false;
}

static bool uses_helper(frame_t *frame, uint32_t *info)
{
    static const char cookie[] = "\x50\x64\xFF\x35\x00\x00\x00\x00", helper[] = "\x6A\xFF\x50\x64\xA1\x00\x00\x00\x00\x50";
    const view_t *view = &frame->tracer->view;
    int load = is(frame, 0, "push", NULL) ? 1 : 0;
    uint32_t handler, target;
    if (!is(frame, load, "mov", NULL) || !is(frame, load + 1, "call", NULL) || !starts(frame->list[load]->text, "eax, ") || !constant(frame->list[load]->text + FROM_EAX, &handler))
        return false;
    const char *called = frame->list[load + 1]->text;
    if (!constant(called, &target))
        return !load && starts(called, "dword ptr [0x") && find_info(frame->tracer, handler, info);
    bool known = load ? view_matches(view, target, cookie, 8) : view_matches(view, target, "\xFF\x25", 2) || view_matches(view, target, helper, sizeof helper - 1);
    return known && find_info(frame->tracer, handler, info);
}

static bool find_pushed_frame(frame_t *frame, int *offset)
{
    uint32_t pushed[PROLOGUE], info;
    int depth = 0, count = 0;
    for (int i = 0; i < frame->count && i < PROLOGUE; i++) {
        const char *text = frame->list[i]->text;
        size_t length = strlen(text), tail = strlen("dword ptr fs:[0]");
        if (is(frame, i, "push", NULL)) {
            depth += 4;
            count += constant(text, &pushed[count]);
        } else if (is(frame, i, "mov", "dword ptr fs:[0], esp")) {
            if (!count)
                return false;
            if (find_info(frame->tracer, pushed[count - 1], &info)) {
                add_continuations(frame, info);
                *offset = depth - 12;
                return true;
            }
            if (count < 2)
                return false;
            add_scopes(frame, pushed[count - 2]);
            *offset = depth - 16;
            return true;
        } else if (!is(frame, i, "mov", NULL) || (strcmp(text, "ebp, esp") && (length < tail || strcmp(text + length - tail, "dword ptr fs:[0]"))))
            return false;
    }
    return false;
}

static void refuse_rare_prologues(const frame_t *frame)
{
    bool moved = is(frame, 0, "push", "ebp") && frame->count > 3 && starts(frame->list[1]->text, "ebp, [esp - ") && is(frame, 2, "sub", NULL);
    bool aligned = is(frame, 0, "push", "ebx") && is(frame, 1, "mov", "ebx, esp") && is(frame, 2, "sub", NULL) && is(frame, 3, "and", NULL)
        && is(frame, 4, "add", "esp, 4") && is(frame, 5, "push", "ebp");
    int next = moved ? 3 : 9;
    if ((moved || aligned) && is(frame, next, "push", "-1") && is(frame, next + 1, "push", NULL))
        task_unsupported(frame->tracer->task, frame->list[0]->address, "an exception frame on a moved stack");
}

static bool find_kind(frame_t *frame, int *offset)
{
    static const char helper[] = "\x64\xA1\x00\x00\x00\x00\x50\x8B\x44\x24\x10\x89\x6C\x24\x10\x8D\x6C\x24\x10";
    uint32_t table, target, info;
    *offset = 4;
    if (is(frame, 0, "push", NULL) && is(frame, 1, "push", NULL) && is(frame, 2, "call", NULL) && constant(frame->list[1]->text, &table)
        && constant(frame->list[2]->text, &target) && view_matches(&frame->tracer->view, target + 5, helper, sizeof helper - 1)) {
        add_scopes(frame, table);
        return true;
    }
    refuse_rare_prologues(frame);
    if (is(frame, 0, "push", "ebp") && is(frame, 1, "mov", "ebp, esp") && is(frame, 2, "push", "-1") && is(frame, 3, "push", NULL)
        && constant(frame->list[3]->text, &target) && installs_frame(frame, 4) && find_info(frame->tracer, target, &info)) {
        add_continuations(frame, info);
        return true;
    }
    if (uses_helper(frame, &info)) {
        add_continuations(frame, info);
        return true;
    }
    return find_pushed_frame(frame, offset);
}

bool find_frame(tracer_t *tracer, uint32_t address, addresses_t *resumes, int *offset)
{
    frame_t frame = {.tracer = tracer, .resumes = resumes};
    const instruction_t *instruction;
    uint32_t at = address;
    resumes->count = 0;
    while (frame.count < SEEN && (instruction = decode(&tracer->decoder, at, address + 5 * SEEN)) != NULL) {
        frame.list[frame.count++] = instruction;
        at = instruction_end(instruction);
    }
    bool found = find_kind(&frame, offset);
    addresses_sort(resumes);
    return found && resumes->count;
}
