// From pcrecomp by sp00nz, https://github.com/sp00nznet/pcrecomp, copyright (c) 2026 sp00nz
// License: MIT. Translated from Python to C and changed for this project on 2026-12-27.
#include "catalog.h"

#include <stdlib.h>
#include <string.h>

#include "function.h"

#define LEAST_THUNKS 16
#define BRANCH_ROUNDS 3
#define MOST_STATES 4096
#define MOST_TRIES 256
#define MOST_CATCHES 64
#define MOST_LEVELS 64
#define NONE 0xFFFFFFFFu

typedef struct {
    const uint8_t *data;
    size_t size;
    uint32_t base;
    bool code;
} scan_t;

static void add_candidate(finder_t *finder, uint32_t address, unsigned marks)
{
    if (!in_code_range(finder->program, address))
        return;
    if (!has_mark(finder, address, QUEUED))
        addresses_add(&finder->queue, address);
    set_mark(finder, address, QUEUED | marks);
}

static void scan_branches(finder_t *finder, const uint8_t *code, size_t size)
{
    for (size_t at = 0; at + 5 < size;) {
        if (code[at] != 0xE8 && code[at] != 0xE9) {
            at++;
            continue;
        }
        uint32_t target = finder->range.start + (uint32_t)at + 5 + number_at(code + at + 1);
        if (program_in_code(finder->program, target))
            add_candidate(finder, target, 0);
        at += 5;
    }
}

static void scan_starts(finder_t *finder, const uint8_t *code, size_t size)
{
    for (size_t at = 0; at + 3 <= size; at++) {
        if (memcmp(code + at, "\x55\x8B\xEC", 3))
            continue;
        bool patchable = at >= 2 && code[at - 2] == 0x8B && code[at - 1] == 0xFF;
        add_candidate(finder, finder->range.start + (uint32_t)at - (patchable ? 2 : 0), 0);
    }
}

static void refuse_thunks(const finder_t *finder, const uint8_t *code, size_t size)
{
    int run = 0;
    for (size_t at = 0; at < size; at++) {
        run = 0;
        for (size_t next = at; next + 5 <= size && code[next] == 0xE9; next += 5, run++)
            if (!in_code_range(finder->program, finder->range.start + (uint32_t)next + 5 + number_at(code + next + 1)))
                break;
        if (run >= LEAST_THUNKS)
            task_unsupported(finder->task, finder->range.start + (uint32_t)at, "a table of jumps by an incremental linker");
    }
}

static void add_scope_table(finder_t *finder, uint32_t table)
{
    for (uint32_t i = 0; i < MOST_LEVELS; i++) {
        uint32_t enclosing = view_number_or_zero(&finder->view, table + 12 * i), filter = view_number_or_zero(&finder->view, table + 12 * i + 4),
                 handler = view_number_or_zero(&finder->view, table + 12 * i + 8);
        if ((enclosing != NONE && enclosing >= i) || !in_code_range(finder->program, handler))
            return;
        if (filter && in_code_range(finder->program, filter)) {
            add_candidate(finder, filter, SEED);
            set_mark(finder, handler, RESUMES);
        } else if (!filter)
            add_candidate(finder, handler, SEED);
    }
}

static bool is_prolog_helper(const uint8_t *code, size_t size)
{
    static const char rest[] = "\x64\xA1\x00\x00\x00\x00\x50\x8B\x44\x24\x10\x89\x6C\x24\x10\x8D\x6C\x24\x10";
    return size >= 5 + sizeof rest - 1 && code[0] == 0x68 && !memcmp(code + 5, rest, sizeof rest - 1);
}

static void scan_handlers(finder_t *finder, const uint8_t *code, size_t size)
{
    addresses_t helpers = {.task = finder->task};
    for (size_t at = 0; at + 18 <= size; at++) {
        if (code[at] != 0x6A || code[at + 1] != 0xFF || code[at + 2] != 0x68 || code[at + 7] != 0x68 || memcmp(code + at + 12, "\x64\xA1\0\0\0\0", 6))
            continue;
        add_scope_table(finder, number_at(code + at + 3));
        at += 17;
    }
    for (size_t at = 0; at < size; at++) {
        if (!is_prolog_helper(code + at, size - at))
            continue;
        addresses_add(&helpers, finder->range.start + (uint32_t)at);
        at += 23;
    }
    for (size_t at = 0; helpers.count && at < size; at++) {
        size_t pushed = code[at] == 0x6A ? 2 : code[at] == 0x68 ? 5 : 0, length = pushed + 10;
        if (!pushed || size - at < length || code[at + pushed] != 0x68 || code[at + pushed + 5] != 0xE8)
            continue;
        if (addresses_have(&helpers, finder->range.start + (uint32_t)(at + length) + number_at(code + at + pushed + 6)))
            add_scope_table(finder, number_at(code + at + pushed + 1));
        at += length - 1;
    }
    addresses_give(&helpers);
}

static bool follows_other_code(const finder_t *finder, uint32_t address)
{
    for (uint32_t back = 1; back < 16; back++) {
        uint32_t before = address - back;
        if (before < finder->range.start)
            return false;
        if (has_mark(finder, before, COVERED) && finder->first[before - finder->range.start] != finder->stamp)
            return true;
        if (!has_mark(finder, before, INSIDE))
            return false;
    }
    return false;
}

static void queue_branches(finder_t *finder, const function_t *function)
{
    for (size_t i = 0; i < function->count; i++) {
        uint32_t target;
        if (!(function->code[i]->name->kind & (IS_JUMP | IS_CALL)) || !instruction_number(function->code[i], &target) || has_mark(finder, target, QUEUED)
            || !program_in_code(finder->program, target))
            continue;
        if (has_mark(finder, target, COVERED)) {
            if (function_at(finder, target) || finder->owner[target - finder->range.start] == function->address)
                continue;
            set_mark(finder, target, ALIAS);
        }
        add_candidate(finder, target, 0);
    }
}

static void queue_pointers(finder_t *finder, const function_t *function)
{
    uint32_t last = 0;
    finder->stamp++;
    for (size_t i = 0; i < function->count; i++) {
        uint32_t address = function->code[i]->address;
        if (in_code_range(finder->program, address))
            finder->first[address - finder->range.start] = finder->stamp;
        if (address > last)
            last = address;
    }
    for (size_t i = 0; i < function->count; i++) {
        const instruction_t *instruction = function->code[i];
        if (instruction->name->kind & (IS_CALL | IS_JUMP | IS_CONDITIONAL))
            continue;
        for (int k = 0; k < instruction->count; k++) {
            uint32_t target = (uint32_t)instruction->operands[k].value;
            if (instruction->operands[k].type != X86_OP_IMM || has_mark(finder, target, QUEUED) || !program_in_code(finder->program, target))
                continue;
            bool loaded = instruction_is(instruction, "mov") && instruction->operands[0].type == X86_OP_REG,
                 own = finder->first[target - finder->range.start] == finder->stamp;
            if (function->address < target && target < last && !own && loaded && !follows_other_code(finder, target))
                continue;
            if (!looks_like_code(finder, target))
                continue;
            add_candidate(finder, target, WEAK | (has_mark(finder, target, COVERED) ? ALIAS : 0));
        }
    }
}

static void drain_queue(finder_t *finder)
{
    while (finder->queue.count) {
        addresses_t queue = finder->queue;
        size_t before = finder->count;
        finder->queue = (addresses_t){.task = finder->task};
        addresses_sort(&queue);
        for (size_t i = 0; i < queue.count; i++)
            if (!function_at(finder, queue.list[i]))
                function_add(finder, queue.list[i], has_mark(finder, queue.list[i], ALIAS));
        addresses_give(&queue);
        size_t after = finder->count;
        for (size_t i = before; i < after; i++)
            queue_branches(finder, &finder->functions[i]);
        for (size_t i = before; i < after; i++)
            queue_pointers(finder, &finder->functions[i]);
    }
}

static void mark_loads(finder_t *finder)
{
    for (int i = 0; i < finder->program->section_count; i++) {
        const section_t *section = &finder->program->sections[i];
        size_t size;
        const uint8_t *code = view_read(&finder->view, finder->program->base + section->start, section->raw_size, &size);
        for (size_t at = 0; program_is_code(section) && at + 5 <= size; at++) {
            size_t length = code[at] == 0xA1 ? 1 : (code[at] == 0xFF && (code[at + 1] == 0x15 || code[at + 1] == 0x25)) || (code[at] == 0x8B && (code[at + 1] & 0xC7) == 5 && code[at + 1] != 0x25) ? 2 : 0;
            if (length && at + length + 4 <= size)
                set_mark(finder, number_at(code + at + length), LOADED);
        }
    }
}

static uint32_t text_end(const view_t *view, uint32_t address)
{
    size_t size;
    const uint8_t *text = view_read(view, address, 512, &size);
    const uint8_t *end = size ? memchr(text, 0, size) : NULL;
    return address + (uint32_t)(end ? (size_t)(end - text) + 1 : size);
}

static void add_range(task_t *task, range_t **ranges, size_t *count, uint32_t start, uint32_t end)
{
    *ranges = task_resize(task, *ranges, *count + 1, sizeof **ranges);
    (*ranges)[(*count)++] = (range_t){start, end};
}

static void add_import_names(finder_t *finder, range_t **ranges, size_t *count, uint32_t table)
{
    uint32_t base = finder->program->base, at = base + table, name;
    if (!table)
        return;
    for (; (name = view_number_or_zero(&finder->view, at)) != 0; at += 4)
        if (!(name & 0x80000000u))
            add_range(finder->task, ranges, count, base + name, text_end(&finder->view, base + name + 2));
    add_range(finder->task, ranges, count, base + table, at + 4);
}

static range_t *loader_tables(finder_t *finder, size_t *count)
{
    range_t *ranges = NULL, resources = program_directory(finder->program, 2);
    uint32_t base = finder->program->base, at = program_directory(finder->program, 1).start, name;
    *count = 0;
    if (resources.start)
        add_range(finder->task, &ranges, count, resources.start, resources.end);
    if (!at)
        return ranges;
    for (; (name = view_number_or_zero(&finder->view, at + 12)) != 0; at += 20) {
        uint32_t names = view_number_or_zero(&finder->view, at), places = view_number_or_zero(&finder->view, at + 16);
        add_range(finder->task, &ranges, count, base + name, text_end(&finder->view, base + name));
        add_range(finder->task, &ranges, count, at, at + 20);
        add_import_names(finder, &ranges, count, names);
        if (places != names)
            add_import_names(finder, &ranges, count, places);
    }
    add_range(finder->task, &ranges, count, at, at + 20);
    return ranges;
}

static bool is_pointer(const finder_t *finder, const scan_t *scan, int64_t at)
{
    return at >= 0 && at + 4 <= (int64_t)scan->size && in_code_range(finder->program, number_at(scan->data + at));
}

static bool is_message(const finder_t *finder, const scan_t *scan, int64_t at)
{
    if (at < 20 || !is_pointer(finder, scan, at))
        return false;
    uint32_t values[5];
    for (int i = 0; i < 5; i++)
        values[i] = number_at(scan->data + at - 20 + 4 * i);
    return values[0] < 0x10000 && (values[1] < 0x10000 || values[1] >= 0xFFFF0000u) && values[2] < 0x10000 && values[3] < 0x10000
        && (values[4] < 0x100 || values[0] == 0xC000);
}

static bool is_last_message(const scan_t *scan, int64_t at)
{
    static const uint8_t zeros[24] = {0};
    return at + 28 <= (int64_t)scan->size && !memcmp(scan->data + at + 4, zeros, sizeof zeros);
}

static bool is_run(const finder_t *finder, const scan_t *scan, int64_t at)
{
    bool before = is_pointer(finder, scan, at - 4), after = is_pointer(finder, scan, at + 4);
    return (before && after) || (before && is_pointer(finder, scan, at - 8)) || (after && is_pointer(finder, scan, at + 8));
}

static bool is_pointer_in_code(const finder_t *finder, const scan_t *scan, int64_t at, bool run)
{
    uint32_t address = scan->base + (uint32_t)at;
    if (at % 4 || address < finder->range.start || address + 4 > finder->range.end)
        return false;
    for (uint32_t i = 0; !run && i < 4; i++)
        if (has_mark(finder, address + i, INSIDE))
            return false;
    return is_pointer(finder, scan, at - 4) || is_pointer(finder, scan, at + 4) || has_mark(finder, address, LOADED)
        || (is_message(finder, scan, at) && (is_message(finder, scan, at - 24) || is_message(finder, scan, at + 24) || is_last_message(scan, at)));
}

static bool is_function_pointer(finder_t *finder, const scan_t *scan, int64_t at)
{
    uint32_t target = number_at(scan->data + at);
    bool run = scan->code && is_run(finder, scan, at);
    if (scan->code && !is_pointer_in_code(finder, scan, at, run))
        return false;
    if (has_mark(finder, target, QUEUED | FOUND | RESUMES))
        return false;
    if (run)
        set_mark(finder, target, TABLE_TARGET);
    if (has_mark(finder, target, COVERED)) {
        static const uint8_t nop = 0x90, int3 = 0xCC;
        if (run || (target % 16 == 0 && (view_matches(&finder->view, target - 1, &nop, 1) || view_matches(&finder->view, target - 1, &int3, 1))))
            return true;
        for (int side = -4; side <= 4; side += 8)
            if (is_pointer(finder, scan, at + side) && has_mark(finder, number_at(scan->data + at + side), COVERED | QUEUED | FOUND))
                return true;
        return false;
    }
    return (run || !has_mark(finder, target, INSIDE)) && looks_like_code(finder, target);
}

static void scan_data(finder_t *finder)
{
    size_t table_count;
    range_t *tables = loader_tables(finder, &table_count);
    addresses_t found = {.task = finder->task};
    mark_loads(finder);
    for (int i = 0; i < finder->program->section_count; i++) {
        const section_t *section = &finder->program->sections[i];
        scan_t scan = {.base = finder->program->base + section->start, .code = program_is_code(section)};
        scan.data = view_read(&finder->view, scan.base, section->raw_size, &scan.size);
        uint8_t *skipped = task_take(finder->task, scan.size, 1);
        for (size_t k = 0; k < table_count; k++)
            for (uint32_t at = tables[k].start > scan.base ? tables[k].start : scan.base; at < tables[k].end && at - scan.base < scan.size; at++)
                skipped[at - scan.base] = 1;
        for (size_t at = 0; at + 4 <= scan.size; at++) {
            if (skipped[at] || !in_code_range(finder->program, number_at(scan.data + at)) || !is_function_pointer(finder, &scan, (int64_t)at))
                continue;
            set_mark(finder, number_at(scan.data + at), FOUND);
            addresses_add(&found, number_at(scan.data + at));
        }
        task_give(finder->task, skipped);
    }
    for (size_t i = 0; i < found.count; i++)
        add_candidate(finder, found.list[i], WEAK);
    addresses_give(&found);
    task_give(finder->task, tables);
}

static void mark_called(finder_t *finder)
{
    for (size_t i = 0; i < finder->count; i++)
        for (size_t k = 0; k < finder->functions[i].calls.count; k++)
            set_mark(finder, finder->functions[i].calls.list[k], CALLED);
}

static void drop_padding(finder_t *finder)
{
    static const uint8_t int3 = 0xCC;
    for (size_t i = 0; i < finder->count; i++) {
        function_t *function = &finder->functions[i];
        if (!has_mark(finder, function->address, CALLED | SEED) && view_matches(&finder->view, function->address, &int3, 1))
            function->gone = true;
    }
}

static void mark_exception_code(finder_t *finder, const uint8_t *code, size_t size)
{
    const view_t *view = &finder->view;
    for (size_t at = 0; at + 6 <= size; at++) {
        uint32_t info = number_at(code + at + 1), magic;
        if (code[at] != 0xB8 || code[at + 5] != 0xE9)
            continue;
        magic = view_number_or_zero(view, info);
        if (magic >= 0x19930520 && magic <= 0x19930522) {
            uint32_t states = view_number_or_zero(view, info + 4), unwind = view_number_or_zero(view, info + 8), tries = view_number_or_zero(view, info + 12),
                     blocks = view_number_or_zero(view, info + 16);
            set_mark(finder, finder->range.start + (uint32_t)at, HANDLER);
            for (uint32_t i = 0; i < states && i < MOST_STATES; i++)
                set_mark(finder, view_number_or_zero(view, unwind + 8 * i + 4), HANDLER);
            for (uint32_t i = 0; i < tries && i < MOST_TRIES; i++) {
                uint32_t catches = view_number_or_zero(view, blocks + 20 * i + 12), list = view_number_or_zero(view, blocks + 20 * i + 16);
                for (uint32_t k = 0; k < catches && k < MOST_CATCHES; k++)
                    set_mark(finder, view_number_or_zero(view, list + 16 * k + 12), HANDLER);
            }
        }
        at += 5;
    }
}

static int by_address(const void *a, const void *b)
{
    uint32_t first = (*(const instruction_t *const *)a)->address, second = (*(const instruction_t *const *)b)->address;
    return (first > second) - (first < second);
}

static void mark_labels(finder_t *finder, const function_t *function, addresses_t *labels)
{
    for (size_t i = 0; i < function->arms.count; i++)
        if (function->arms.list[i] != function->address && has_mark(finder, function->arms.list[i], ARM))
            addresses_add(labels, function->arms.list[i]);
    qsort(function->code, function->count, sizeof *function->code, by_address);
    for (size_t i = 0; i < function->count; i++) {
        const instruction_t *at = function->code[i];
        unsigned ends = IS_CALL | IS_PLAIN_RETURN | IS_JUMP | IS_CONDITIONAL | IS_BREAK;
        uint32_t next = i + 1 < function->count ? function->code[i + 1]->address : 0;
        int64_t target;
        if (next == instruction_end(at) && !(at->name->kind & ends) && next != function->address && has_mark(finder, next, ARM) && !has_mark(finder, next, WEAK))
            addresses_add(labels, next);
        if (at->name->kind & IS_CONDITIONAL && !strncmp(at->text, "0x", 2) && text_number(at->text, &target) && (uint32_t)target != function->address
            && has_mark(finder, (uint32_t)target, ARM) && !has_mark(finder, (uint32_t)target, WEAK))
            addresses_add(labels, (uint32_t)target);
    }
}

static void find_aliases(finder_t *finder, const uint8_t *code, size_t size)
{
    addresses_t labels = {.task = finder->task};
    for (size_t i = 0; i < finder->count; i++) {
        const function_t *function = &finder->functions[i];
        if (!function->gone && !function->alias && !has_mark(finder, function->address, CALLED | SEED))
            set_mark(finder, function->address, ARM);
    }
    for (size_t i = 0; i < finder->count; i++)
        if (!finder->functions[i].gone)
            mark_labels(finder, &finder->functions[i], &labels);
    mark_exception_code(finder, code, size);
    for (size_t i = 0; i < finder->count; i++)
        if (has_mark(finder, finder->functions[i].address, HANDLER) && !has_mark(finder, finder->functions[i].address, SEED))
            finder->functions[i].alias = true;
    for (size_t i = 0; i < labels.count; i++)
        function_at(finder, labels.list[i])->alias = true;
    addresses_give(&labels);
}

static uint32_t next_start(const finder_t *finder, const addresses_t *starts, uint32_t address)
{
    size_t low = 0, high = starts->count;
    while (low < high) {
        size_t middle = (low + high) / 2;
        if (starts->list[middle] <= address)
            low = middle + 1;
        else
            high = middle;
    }
    return low < starts->count ? starts->list[low] : finder->range.end;
}

static void clamp_sizes(finder_t *finder)
{
    addresses_t starts = {.task = finder->task};
    for (size_t i = 0; i < finder->count; i++)
        if (!finder->functions[i].gone && !finder->functions[i].alias)
            addresses_add(&starts, finder->functions[i].address);
    addresses_sort(&starts);
    for (size_t i = 0; i < finder->count; i++) {
        function_t *function = &finder->functions[i];
        uint32_t limit = next_start(finder, &starts, function->address) - function->address;
        if (function->size > limit)
            function->size = limit;
    }
    addresses_give(&starts);
}

static void want(finder_t *finder, const entry_t *entry, uint32_t target, addresses_t *wanted)
{
    bool own = target >= entry->address && target - entry->address < entry->size;
    if (!own && in_code_range(finder->program, target) && !has_mark(finder, target, LISTED | INSIDE))
        addresses_add(wanted, target);
}

static void find_wanted(finder_t *finder, const entry_t *entry, addresses_t *wanted)
{
    addresses_t arms = {.task = finder->task};
    const instruction_t *instruction;
    for (uint32_t at = entry->address; (instruction = decode(&finder->decoder, at, entry->address + entry->size)) != NULL; at = instruction_end(instruction)) {
        uint32_t table;
        if (!(instruction->name->kind & IS_BRANCH))
            continue;
        if (instruction->name->kind & IS_JUMP && instruction_table(instruction, &table)) {
            table_entries(&finder->view, table, in_code_range, table_limit(&finder->view, at), &arms);
            for (size_t i = 0; i < arms.count; i++)
                want(finder, entry, arms.list[i], wanted);
        }
        for (int i = 0; i < instruction->count; i++)
            if (instruction->operands[i].type == X86_OP_IMM)
                want(finder, entry, (uint32_t)instruction->operands[i].value, wanted);
    }
    addresses_give(&arms);
}

static void add_entry(finder_t *finder, catalog_t *catalog, size_t *room, entry_t entry)
{
    if (catalog->count == *room) {
        *room = *room ? *room * 2 : 1024;
        catalog->entries = task_resize(finder->task, catalog->entries, *room, sizeof *catalog->entries);
    }
    catalog->entries[catalog->count++] = entry;
    set_mark(finder, entry.address, LISTED);
}

static int by_entry(const void *a, const void *b)
{
    uint32_t first = ((const entry_t *)a)->address, second = ((const entry_t *)b)->address;
    return (first > second) - (first < second);
}

static void close_branches(finder_t *finder, catalog_t *catalog)
{
    addresses_t wanted = {.task = finder->task}, starts = {.task = finder->task};
    size_t room = 0, own, kept = 0;
    for (size_t i = 0; i < finder->count; i++)
        if (!finder->functions[i].gone)
            add_entry(finder, catalog, &room, (entry_t){finder->functions[i].address, finder->functions[i].size, finder->functions[i].alias});
    own = catalog->count;
    for (int round = 0; round < BRANCH_ROUNDS; round++) {
        wanted.count = starts.count = 0;
        for (size_t i = 0; i < catalog->count; i++) {
            find_wanted(finder, &catalog->entries[i], &wanted);
            addresses_add(&starts, catalog->entries[i].address);
        }
        if (!wanted.count)
            break;
        addresses_sort(&wanted);
        addresses_sort(&starts);
        for (size_t i = 0; i < wanted.count; i++)
            add_entry(finder, catalog, &room, (entry_t){wanted.list[i], next_start(finder, &starts, wanted.list[i]) - wanted.list[i], true});
    }
    qsort(catalog->entries + own, catalog->count - own, sizeof *catalog->entries, by_entry);
    kept = own;
    for (size_t i = own; i < catalog->count; i++)
        if (function_add(finder, catalog->entries[i].address, true))
            catalog->entries[kept++] = catalog->entries[i];
    catalog->count = kept;
    qsort(catalog->entries, catalog->count, sizeof *catalog->entries, by_entry);
    addresses_give(&wanted);
    addresses_give(&starts);
}

static void give_finder(finder_t *finder)
{
    for (size_t i = 0; i < finder->count; i++) {
        function_t *function = &finder->functions[i];
        task_give(finder->task, function->code);
        task_give(finder->task, function->tables);
        addresses_give(&function->calls);
        addresses_give(&function->arms);
    }
    task_give(finder->task, finder->functions);
    task_give(finder->task, finder->marks);
    task_give(finder->task, finder->owner);
    task_give(finder->task, finder->place);
    task_give(finder->task, finder->first);
    task_give(finder->task, finder->second);
    addresses_give(&finder->queue);
    decoder_give(&finder->decoder);
}

void catalog_find(catalog_t *catalog, const program_t *program, const addresses_t *entries)
{
    task_t *task = program->task;
    size_t range = program->code.end - program->code.start, size;
    finder_t *finder = task_take(task, 1, sizeof *finder);
    *finder = (finder_t){.program = program, .task = task, .view = {program, false}, .range = program->code, .queue = {.task = task}};
    *catalog = (catalog_t){0};
    decoder_open(&finder->decoder, finder->view);
    finder->marks = task_take(task, range, sizeof *finder->marks);
    finder->owner = task_take(task, range, sizeof *finder->owner);
    finder->place = task_take(task, range, sizeof *finder->place);
    finder->first = task_take(task, range, sizeof *finder->first);
    finder->second = task_take(task, range, sizeof *finder->second);
    const uint8_t *code = view_read(&finder->view, program->code.start, range, &size);
    refuse_thunks(finder, code, size);
    scan_handlers(finder, code, size);
    for (size_t i = 0; i < entries->count; i++)
        add_candidate(finder, entries->list[i], SEED);
    add_candidate(finder, program->base + program->entry, SEED);
    scan_branches(finder, code, size);
    scan_starts(finder, code, size);
    drain_queue(finder);
    scan_data(finder);
    drain_queue(finder);
    mark_called(finder);
    drop_misplaced(finder);
    drop_padding(finder);
    find_aliases(finder, code, size);
    clamp_sizes(finder);
    close_branches(finder, catalog);
    give_finder(finder);
}
