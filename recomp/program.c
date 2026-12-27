// From pcrecomp by sp00nz, https://github.com/sp00nznet/pcrecomp, copyright (c) 2026 sp00nz
// License: MIT. Translated from Python to C and changed for this project on 2026-12-27.
#include "program.h"

#include <stdlib.h>
#include <string.h>

#include "disk.h"

#define CODE 0x20000020u
#define PE32 0x10B
#define I386 0x14C
#define SECTION_SIZE 40
#define EXPORTS 0
#define IMPORTS 1
#define RELOCATIONS 5
#define DELAYED_IMPORTS 13
#define BY_NUMBER 0x80000000u
#define DESCRIPTOR_SIZE 20
#define LARGEST_IMAGE 0x10000000u

uint32_t number_at(const uint8_t *bytes)
{
    return bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 | (uint32_t)bytes[3] << 24;
}

static uint32_t half_at(const uint8_t *bytes)
{
    return bytes[0] | (uint32_t)bytes[1] << 8;
}

static uint32_t memory_size(const section_t *section)
{
    return section->virtual_size > section->raw_size ? section->virtual_size : section->raw_size;
}

const uint8_t *view_read(const view_t *view, uint32_t address, size_t size, size_t *got)
{
    const program_t *program = view->program;
    uint32_t place = address - program->base;
    *got = 0;
    if (address < program->base)
        return NULL;
    if (view->mapped) {
        if (place >= program->mapped_size)
            return NULL;
        *got = size < program->mapped_size - place ? size : program->mapped_size - place;
        return program->mapped + place;
    }
    for (int i = 0; i < program->section_count; i++) {
        const section_t *section = &program->sections[i];
        if (place < section->start || place - section->start >= section->raw_size)
            continue;
        size_t offset = (size_t)section->raw_offset + (place - section->start);
        if (offset >= program->file_size)
            return NULL;
        *got = size < program->file_size - offset ? size : program->file_size - offset;
        return program->file + offset;
    }
    return NULL;
}

bool view_number(const view_t *view, uint32_t address, uint32_t *number)
{
    size_t got;
    const uint8_t *bytes = view_read(view, address, 4, &got);
    *number = got == 4 ? number_at(bytes) : 0;
    return got == 4;
}

uint32_t view_number_or_zero(const view_t *view, uint32_t address)
{
    uint32_t number;
    view_number(view, address, &number);
    return number;
}

bool view_matches(const view_t *view, uint32_t address, const void *bytes, size_t size)
{
    size_t got;
    const uint8_t *found = view_read(view, address, size, &got);
    return got == size && !memcmp(found, bytes, size);
}

bool program_is_code(const section_t *section)
{
    return section->traits & CODE;
}

bool program_in_code(const program_t *program, uint32_t address)
{
    for (int i = 0; i < program->section_count; i++) {
        const section_t *section = &program->sections[i];
        if (program_is_code(section) && strcmp(section->name, ".bind") && address >= program->base + section->start
            && address - program->base - section->start < section->raw_size)
            return true;
    }
    return false;
}

range_t program_directory(const program_t *program, int number)
{
    range_t range = {0, 0};
    const uint8_t *optional = program->file + number_at(program->file + 0x3C) + 24;
    if ((uint32_t)number < number_at(optional + 92)) {
        uint32_t start = number_at(optional + 96 + 8 * number), size = number_at(optional + 100 + 8 * number);
        if (start && size)
            range = (range_t){program->base + start, program->base + start + size};
    }
    return range;
}

static void read_headers(program_t *program, const char *path)
{
    task_t *task = program->task;
    const uint8_t *file = program->file;
    size_t size = program->file_size;
    uint32_t header = size >= 0x40 && file[0] == 'M' && file[1] == 'Z' ? number_at(file + 0x3C) : 0;
    if (!header || header > size || size - header < 24 + 96 + 16 * 8 || memcmp(file + header, "PE\0\0", 4)
        || half_at(file + header + 4) != I386 || half_at(file + header + 24) != PE32)
        task_stop(task, "%s is not a 32-bit Windows program", path);
    program->entry = number_at(file + header + 40);
    program->base = number_at(file + header + 52);
    program->section_count = (int)half_at(file + header + 6);
    program->sections = task_take(task, (size_t)program->section_count, sizeof *program->sections);
    size_t table = (size_t)header + 24 + half_at(file + header + 20);
    uint32_t previous = 0;
    for (int i = 0; i < program->section_count; i++, table += SECTION_SIZE) {
        if (table > size || size - table < SECTION_SIZE)
            task_stop(task, "%s ends in the middle of its headers", path);
        section_t *section = &program->sections[i];
        memcpy(section->name, file + table, 8);
        section->virtual_size = number_at(file + table + 8);
        section->start = number_at(file + table + 12);
        section->raw_size = number_at(file + table + 16);
        section->raw_offset = number_at(file + table + 20);
        section->traits = number_at(file + table + 36);
        if (section->raw_offset > size || section->raw_size > size - section->raw_offset || section->start < previous
            || section->start >= LARGEST_IMAGE || memory_size(section) > LARGEST_IMAGE || section->raw_offset % 512 || section->start % 4096)
            task_stop(task, "%s has an unusual section %s", path, section->name);
        previous = section->start + memory_size(section);
    }
}

static void map_sections(program_t *program)
{
    uint32_t first = 0;
    for (int i = 0; i < program->section_count; i++) {
        const section_t *section = &program->sections[i];
        if (!section->virtual_size && !section->raw_size)
            continue;
        program->mapped_size = (size_t)section->start + section->raw_size;
        if (section->raw_size && (!first || section->raw_offset < first))
            first = section->raw_offset;
    }
    program->mapped = task_take(program->task, program->mapped_size, 1);
    memcpy(program->mapped, program->file, first < program->mapped_size ? first : program->mapped_size);
    for (int i = 0; i < program->section_count; i++) {
        const section_t *section = &program->sections[i];
        memcpy(program->mapped + section->start, program->file + section->raw_offset, section->raw_size);
    }
}

static void find_code(program_t *program, const char *path)
{
    for (int i = 0; i < program->section_count; i++) {
        const section_t *section = &program->sections[i];
        if (!program_is_code(section) || !strcmp(section->name, ".bind") || !strcmp(section->name, ".rsrc") || !strcmp(section->name, ".reloc"))
            continue;
        uint32_t start = program->base + section->start, end = start + memory_size(section);
        if (!program->code.end || start < program->code.start)
            program->code.start = start;
        if (end > program->code.end)
            program->code.end = end;
    }
    if (!program->code.end)
        task_stop(program->task, "%s has no code", path);
}

static bool is_setjmp(const view_t *view, uint32_t name)
{
    return view_matches(view, name, "_setjmp3", 9) || view_matches(view, name, "_setjmp", 8) || view_matches(view, name, "setjmp", 7);
}

static void read_imports(program_t *program)
{
    view_t view = {program, true};
    uint32_t at = program_directory(program, IMPORTS).start;
    for (; at && view_number_or_zero(&view, at + 12); at += DESCRIPTOR_SIZE) {
        uint32_t names = view_number_or_zero(&view, at), places = view_number_or_zero(&view, at + 16), value;
        for (uint32_t i = 0; (value = view_number_or_zero(&view, program->base + (names ? names : places) + i)) != 0; i += 4) {
            uint32_t place = program->base + places + i;
            if (!program->imports.end || place < program->imports.start)
                program->imports.start = place;
            if (place + 4 > program->imports.end)
                program->imports.end = place + 4;
            if (!(value & BY_NUMBER) && is_setjmp(&view, program->base + value + 2))
                addresses_add(&program->setjmp, place);
        }
    }
    addresses_sort(&program->setjmp);
}

static void free_file(void *file)
{
    free(file);
}

void program_open(program_t *program, task_t *task, const char *path)
{
    *program = (program_t){.task = task, .setjmp = {.task = task}};
    char *file = disk_read(path, &program->file_size);
    if (!file)
        task_stop(task, "cannot read %s", path);
    task_at_end(task, free_file, file);
    program->file = (uint8_t *)file;
    read_headers(program, path);
    map_sections(program);
    find_code(program, path);
    if (program_directory(program, EXPORTS).start)
        task_unsupported(task, program_directory(program, EXPORTS).start, "the program has exports");
    if (program_directory(program, RELOCATIONS).start)
        task_unsupported(task, program_directory(program, RELOCATIONS).start, "the program has relocations");
    if (program_directory(program, DELAYED_IMPORTS).start)
        task_unsupported(task, program_directory(program, DELAYED_IMPORTS).start, "the program has delayed imports");
    read_imports(program);
}
