// From pcrecomp by sp00nz, https://github.com/sp00nznet/pcrecomp, copyright (c) 2026 sp00nz
// License: MIT. Translated from Python to C and changed for this project on 2026-12-27.
#include "function.h"

#include <string.h>

#define WINDOW 0x2000u
#define REACH 0x10000u
#define MOST_INSTRUCTIONS 8192
#define ROUNDS 4
#define INT3 0xCC

typedef struct {
    finder_t *finder;
    function_t *function;
    addresses_t pending, arms;
    size_t room;
    int passed;
} walk_t;

static bool was_started(const finder_t *finder, uint32_t address)
{
    return in_code_range(finder->program, address) && finder->first[address - finder->range.start] == finder->stamp;
}

static void add_to_body(walk_t *walk, const instruction_t *instruction)
{
    finder_t *finder = walk->finder;
    function_t *function = walk->function;
    uint32_t place = instruction->address - finder->range.start;
    walk->passed++;
    if (finder->second[place] == finder->stamp)
        return;
    finder->second[place] = finder->stamp;
    if (function->body_count == walk->room) {
        walk->room = walk->room ? walk->room * 2 : 16;
        function->body = task_resize(finder->task, function->body, walk->room, sizeof *function->body);
    }
    function->body[function->body_count++] = instruction;
}

static void add_target(walk_t *walk, uint32_t target)
{
    uint32_t start = walk->function->address;
    if (target >= start && target < walk->finder->range.end && target - start < REACH && !was_started(walk->finder, target))
        addresses_add(&walk->pending, target);
}

static bool follow(walk_t *walk, const instruction_t *instruction)
{
    finder_t *finder = walk->finder;
    const char *name = instruction->name->last;
    bool jump = !strcmp(name, "jmp");
    int64_t target;
    uint32_t table;
    if (instruction->name->kind & ENDS_WALK)
        return false;
    if (*name != 'j')
        return true;
    if (!strncmp(instruction->text, "0x", 2) && text_number(instruction->text, &target))
        add_target(walk, (uint32_t)target);
    else if (jump && instruction_table(instruction, &table)) {
        table_entries(&finder->view, table, in_code_range, table_limit(&finder->view, instruction->address), &walk->arms);
        for (size_t i = 0; i < walk->arms.count; i++)
            add_target(walk, walk->arms.list[i]);
    }
    return !jump;
}

static void walk_body(finder_t *finder, function_t *function)
{
    walk_t walk = {.finder = finder, .function = function, .pending = {.task = finder->task}, .arms = {.task = finder->task}};
    function->walked = true;
    finder->stamp++;
    addresses_add(&walk.pending, function->address);
    while (walk.pending.count && walk.passed < MOST_INSTRUCTIONS) {
        uint32_t at = walk.pending.list[--walk.pending.count];
        bool goes_on = true;
        while (goes_on && walk.passed < MOST_INSTRUCTIONS && in_code_range(finder->program, at) && !was_started(finder, at)) {
            uint32_t from = at, end = finder->range.end - at < WINDOW ? finder->range.end : at + WINDOW;
            const instruction_t *instruction;
            finder->first[at - finder->range.start] = finder->stamp;
            while (goes_on && (instruction = decode(&finder->decoder, at, end)) != NULL) {
                add_to_body(&walk, instruction);
                at = instruction_end(instruction);
                goes_on = follow(&walk, instruction);
                if (was_started(finder, at))
                    break;
            }
            if (at == from)
                break;
        }
    }
    addresses_give(&walk.pending);
    addresses_give(&walk.arms);
}

static bool is_misplaced(finder_t *finder, const function_t *function)
{
    return has_mark(finder, function->address, INSIDE) && !has_mark(finder, function->address, KEPT);
}

static void mark_bodies(finder_t *finder, const uint8_t *skipped, int most)
{
    clear_marks(finder, INSIDE);
    for (size_t i = 0; i < finder->count; i++) {
        function_t *function = &finder->functions[i];
        if (function->gone || !function->size || (skipped[i] && skipped[i] <= most))
            continue;
        if (!function->walked)
            walk_body(finder, function);
        for (size_t k = 0; k < function->body_count; k++)
            for (uint32_t at = function->body[k]->address + 1; at < instruction_end(function->body[k]); at++)
                set_mark(finder, at, INSIDE);
    }
}

static bool cuts_kept_function(finder_t *finder, function_t *function)
{
    if (!function->walked)
        walk_body(finder, function);
    for (size_t k = 0; k < function->body_count; k++)
        for (uint32_t at = function->body[k]->address + 1; at < instruction_end(function->body[k]); at++)
            if (has_mark(finder, at, KEPT) && function_at(finder, at))
                return true;
    return false;
}

static void mark_kept(finder_t *finder)
{
    clear_marks(finder, KEPT);
    for (size_t i = 0; i < finder->count; i++) {
        const function_t *function = &finder->functions[i];
        uint8_t before = INT3;
        if (function->gone)
            continue;
        for (size_t k = 0; k < function->calls.count; k++)
            set_mark(finder, function->calls.list[k], KEPT);
        if (has_mark(finder, function->address, SEED | TABLE_TARGET)
            || (function->address % 16 == 0 && function->address > finder->range.start && view_matches(&finder->view, function->address - 1, &before, 1)))
            set_mark(finder, function->address, KEPT);
    }
}

static bool drop_round(finder_t *finder, uint8_t *dropped)
{
    bool any = false;
    memset(dropped, 0, finder->count);
    mark_kept(finder);
    for (size_t i = 0; i < finder->count; i++) {
        function_t *function = &finder->functions[i];
        if (!function->gone && function->size && has_mark(finder, function->address, WEAK) && !has_mark(finder, function->address, KEPT))
            dropped[i] = cuts_kept_function(finder, function);
    }
    mark_bodies(finder, dropped, 1);
    for (size_t i = 0; i < finder->count; i++)
        if (!dropped[i] && !finder->functions[i].gone && is_misplaced(finder, &finder->functions[i]))
            dropped[i] = 2;
    mark_bodies(finder, dropped, 2);
    for (size_t i = 0; i < finder->count; i++)
        if (dropped[i] == 1 || (dropped[i] == 2 && is_misplaced(finder, &finder->functions[i])))
            any = finder->functions[i].gone = true;
    return any;
}

void drop_misplaced(finder_t *finder)
{
    uint16_t *marks = task_take(finder->task, finder->range.end - finder->range.start, sizeof *marks);
    uint8_t *dropped = task_take(finder->task, finder->count, 1);
    memcpy(marks, finder->marks, (finder->range.end - finder->range.start) * sizeof *marks);
    for (int round = 0; round < ROUNDS && drop_round(finder, dropped); round++)
        continue;
    memcpy(finder->marks, marks, (finder->range.end - finder->range.start) * sizeof *marks);
    task_give(finder->task, dropped);
    task_give(finder->task, marks);
    for (size_t i = 0; i < finder->count; i++) {
        task_give(finder->task, finder->functions[i].body);
        finder->functions[i].body = NULL;
    }
}
