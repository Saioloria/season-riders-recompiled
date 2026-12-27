// From pcrecomp by sp00nz, https://github.com/sp00nznet/pcrecomp, copyright (c) 2026 sp00nz
// License: MIT. Translated from Python to C and changed for this project on 2026-12-27.
#include "function.h"

#include <stdlib.h>
#include <string.h>

#define WINDOW 8192
#define PROBE 4096
#define FARTHEST 0x100000u
#define NOP 0x90
#define INT3 0xCC

typedef struct {
    const char *bytes;
    size_t size;
} filler_t;

static const filler_t fillers[] = {
    {"\x8D\xA4\x24\x00\x00\x00\x00", 7},
    {"\x8D\x9B\x00\x00\x00\x00", 6},
    {"\x8D\x64\x24\x00", 4},
    {"\x8D\x49\x00", 3},
};

bool has_mark(const finder_t *finder, uint32_t address, unsigned marks)
{
    return address >= finder->range.start && address < finder->range.end && finder->marks[address - finder->range.start] & marks;
}

void set_mark(finder_t *finder, uint32_t address, unsigned marks)
{
    if (address >= finder->range.start && address < finder->range.end)
        finder->marks[address - finder->range.start] |= (uint16_t)marks;
}

void clear_marks(finder_t *finder, unsigned marks)
{
    for (uint32_t i = 0; i < finder->range.end - finder->range.start; i++)
        finder->marks[i] &= (uint16_t)~marks;
}

function_t *function_at(finder_t *finder, uint32_t address)
{
    if (address < finder->range.start || address >= finder->range.end)
        return NULL;
    uint32_t place = finder->place[address - finder->range.start];
    return place && !finder->functions[place - 1].gone ? &finder->functions[place - 1] : NULL;
}

static bool stamped(const finder_t *finder, const uint32_t *stamps, uint32_t address)
{
    return address >= finder->range.start && address < finder->range.end && stamps[address - finder->range.start] == finder->stamp;
}

static bool stamp(const finder_t *finder, uint32_t *stamps, uint32_t address)
{
    if (address < finder->range.start || address >= finder->range.end || stamps[address - finder->range.start] == finder->stamp)
        return false;
    stamps[address - finder->range.start] = finder->stamp;
    return true;
}

static size_t filler_at(const uint8_t *bytes, size_t size)
{
    for (size_t i = 0; i < sizeof fillers / sizeof fillers[0]; i++)
        if (size >= fillers[i].size && !memcmp(bytes, fillers[i].bytes, fillers[i].size))
            return fillers[i].size;
    return 0;
}

static bool ends_with_filler(const view_t *view, uint32_t address)
{
    for (size_t i = 0; i < sizeof fillers / sizeof fillers[0]; i++)
        if (view_matches(view, address - (uint32_t)fillers[i].size, fillers[i].bytes, fillers[i].size))
            return true;
    return false;
}

static uint32_t past_padding(const finder_t *finder, uint32_t address)
{
    uint32_t next = (address + 15) & ~15u, end = next - address;
    size_t size, at = 0;
    if (!end)
        return address;
    const uint8_t *bytes = view_read(&finder->view, address, end + 8, &size);
    if (size != end + 8)
        return address;
    bool filler = ends_with_filler(&finder->view, address), by_hand = filler;
    while (at < end) {
        size_t length = filler_at(bytes + at, size - at);
        if (bytes[at] == NOP || bytes[at] == INT3) {
            at++;
            filler = false;
        } else if (length) {
            at += length;
            filler = by_hand = true;
        } else if (filler && bytes[at] == 0x8B && bytes[at + 1] == 0xFF) {
            at += 2;
            filler = false;
        } else
            return address;
    }
    if (at != end || bytes[end] == NOP || bytes[end] == INT3 || filler_at(bytes + end, size - end))
        return address;
    return by_hand && memcmp(bytes + end, "\x55\x8B\xEC", 3) ? address : next;
}

static bool section_end(const program_t *program, uint32_t address, range_t *range)
{
    for (int i = 0; i < program->section_count; i++) {
        const section_t *section = &program->sections[i];
        range->start = program->base + section->start;
        range->end = range->start + section->raw_size;
        if (program_is_code(section) && address >= range->start && address < range->end)
            return true;
    }
    return false;
}

static bool is_letter(uint8_t byte)
{
    return byte >= 0x20 && byte < 0x7F;
}

static bool looks_like_data(const uint8_t *data, size_t size, uint32_t address, range_t section)
{
    if (address % 4 == 0 && size >= 12) {
        int pointers = 0;
        for (int i = 0; i < 12; i += 4)
            pointers += number_at(data + i) >= section.start && number_at(data + i) < section.end;
        if (pointers == 3)
            return true;
    }
    size_t letters = 0;
    while (letters < size && is_letter(data[letters]))
        letters++;
    bool pushes = size >= 2 && data[0] >= 0x50 && data[0] <= 0x57 && data[1] >= 0x50 && data[1] <= 0x57;
    if (letters >= 4 && letters < size && !data[letters] && !pushes)
        return true;
    letters = 0;
    while (2 * letters + 1 < size && is_letter(data[2 * letters]) && !data[2 * letters + 1])
        letters++;
    return letters >= 4 && 2 * letters + 2 <= size && !data[2 * letters] && !data[2 * letters + 1];
}

bool looks_like_code(finder_t *finder, uint32_t address)
{
    range_t section;
    if (!section_end(finder->program, address, &section))
        return false;
    uint32_t window = section.end - address < PROBE ? section.end - address : PROBE, end = address;
    size_t size;
    const uint8_t *data = view_read(&finder->view, address, window, &size);
    if (!size || looks_like_data(data, size, address, section))
        return false;
    int zeros = 0;
    for (const instruction_t *at; (at = decode(&finder->decoder, end, address + (uint32_t)size)) != NULL; end = instruction_end(at)) {
        if (at->name->kind & (IS_PLAIN_RETURN | IS_JUMP))
            return true;
        if (at->name->kind & IS_NEVER_COMPILED)
            return false;
        zeros = at->size == 2 && !at->bytes[0] && !at->bytes[1] ? zeros + 1 : 0;
        if (zeros >= 4)
            return false;
    }
    return end + 15 >= address + window && address + window < section.end;
}

static bool is_near(uint32_t address, uint32_t start)
{
    return (address > start ? address - start : start - address) < FARTHEST;
}

static void add_leader(finder_t *finder, addresses_t *leaders, addresses_t *pending, uint32_t address)
{
    if (stamp(finder, finder->first, address))
        addresses_add(leaders, address);
    if (!stamped(finder, finder->second, address))
        addresses_add(pending, address);
}

static void follow_table(finder_t *finder, function_t *function, const instruction_t *jump, addresses_t *leaders, addresses_t *pending)
{
    const operand_t *operand = jump->operands;
    if (!jump->count || operand->type != X86_OP_MEM || operand->scale != 4 || !operand->index)
        return;
    addresses_t arms = {.task = finder->task};
    uint32_t table = (uint32_t)operand->value;
    table_entries(&finder->view, table, program_in_code, table_limit(&finder->view, jump->address), &arms);
    if (arms.count) {
        while (view_number_or_zero(&finder->view, table) != arms.list[0])
            table += 4;
        function->tables = task_resize(finder->task, function->tables, function->table_count + 1, sizeof *function->tables);
        function->tables[function->table_count++] = (range_t){table, table + 4 * (uint32_t)arms.count};
    }
    for (size_t i = 0; i < arms.count; i++) {
        addresses_add(&function->arms, arms.list[i]);
        add_leader(finder, leaders, pending, arms.list[i]);
    }
    addresses_give(&arms);
}

static void walk_paths(finder_t *finder, function_t *function, addresses_t *leaders)
{
    addresses_t pending = {.task = finder->task};
    uint32_t start = function->address;
    add_leader(finder, leaders, &pending, start);
    while (pending.count) {
        uint32_t address = pending.list[--pending.count], at = address, target = 0;
        if (!program_in_code(finder->program, address) || !stamp(finder, finder->second, address))
            continue;
        const instruction_t *instruction;
        bool ended = false;
        for (; !ended && (instruction = decode(&finder->decoder, at, address + WINDOW)) != NULL; at = instruction_end(instruction)) {
            unsigned kind = instruction->name->kind;
            bool direct = instruction_number(instruction, &target), known = direct && target && program_in_code(finder->program, target);
            if (kind & IS_CALL) {
                if (known)
                    addresses_add(&function->calls, target);
                continue;
            }
            ended = kind & (IS_CONDITIONAL | IS_JUMP | IS_PLAIN_RETURN | IS_BREAK);
            if (kind & (IS_CONDITIONAL | IS_JUMP) && known && is_near(target, start))
                add_leader(finder, leaders, &pending, target);
            if (kind & IS_CONDITIONAL)
                add_leader(finder, leaders, &pending, instruction_end(instruction));
            if (kind & IS_JUMP && !direct)
                follow_table(finder, function, instruction, leaders, &pending);
        }
        if (!ended && at != address && !stamped(finder, finder->second, at))
            add_leader(finder, leaders, &pending, at);
    }
    addresses_give(&pending);
}

static uint32_t collect_blocks(finder_t *finder, function_t *function, const addresses_t *leaders)
{
    size_t room = 0;
    uint32_t end = 0;
    for (size_t i = 0; i < leaders->count; i++) {
        uint32_t leader = leaders->list[i], at = leader;
        const instruction_t *instruction;
        if (!program_in_code(finder->program, leader))
            continue;
        while ((instruction = decode(&finder->decoder, at, leader + WINDOW)) != NULL) {
            if (at != leader && stamped(finder, finder->first, at))
                break;
            if (function->count == room) {
                room = room ? room * 2 : 16;
                function->code = task_resize(finder->task, function->code, room, sizeof *function->code);
            }
            function->code[function->count++] = instruction;
            at = instruction_end(instruction);
            if (instruction->name->kind & (IS_PLAIN_RETURN | IS_CONDITIONAL | IS_JUMP | IS_BREAK))
                break;
        }
        if (at != leader && at > end)
            end = at;
    }
    if (function->count)
        function->code = task_resize(finder->task, function->code, function->count, sizeof *function->code);
    return end;
}

static void mark_inside(finder_t *finder, uint32_t start, uint32_t end)
{
    for (; start < end; start++)
        set_mark(finder, start, INSIDE);
}

function_t *function_add(finder_t *finder, uint32_t address, bool alias)
{
    if (address >= finder->program->imports.start && address < finder->program->imports.end)
        return NULL;
    uint32_t real = past_padding(finder, address);
    if (real != address) {
        if (!has_mark(finder, real, QUEUED)) {
            set_mark(finder, real, QUEUED);
            addresses_add(&finder->queue, real);
        }
        return NULL;
    }
    if (view_matches(&finder->view, address, "\0\0\0\0", 4) || !program_in_code(finder->program, address))
        return NULL;
    function_t function = {.address = address, .alias = alias, .calls = {.task = finder->task}, .arms = {.task = finder->task}};
    addresses_t leaders = {.task = finder->task};
    finder->stamp++;
    walk_paths(finder, &function, &leaders);
    addresses_sort(&leaders);
    addresses_sort(&function.calls);
    function.size = collect_blocks(finder, &function, &leaders) - address;
    addresses_give(&leaders);
    if (!function.count)
        return NULL;
    if (finder->count == finder->room) {
        finder->room = finder->room ? finder->room * 2 : 1024;
        finder->functions = task_resize(finder->task, finder->functions, finder->room, sizeof *finder->functions);
    }
    finder->functions[finder->count++] = function;
    finder->place[address - finder->range.start] = (uint32_t)finder->count;
    for (size_t i = 0; i < function.count; i++) {
        uint32_t at = function.code[i]->address;
        if (in_code_range(finder->program, at) && !finder->owner[at - finder->range.start])
            finder->owner[at - finder->range.start] = address;
        set_mark(finder, at, COVERED);
        mark_inside(finder, at + 1, instruction_end(function.code[i]));
    }
    for (size_t i = 0; i < function.table_count; i++)
        if (function.tables[i].end - function.tables[i].start >= 8)
            mark_inside(finder, function.tables[i].start, function.tables[i].end);
    return &finder->functions[finder->count - 1];
}
