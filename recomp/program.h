#ifndef SR_RECOMP_PROGRAM_H
#define SR_RECOMP_PROGRAM_H

#include "base.h"

typedef struct {
    char name[9];
    uint32_t start, virtual_size, raw_offset, raw_size, traits;
} section_t;

typedef struct {
    uint32_t start, end;
} range_t;

typedef struct {
    task_t *task;
    uint8_t *file, *mapped;
    size_t file_size, mapped_size;
    uint32_t base, entry;
    section_t *sections;
    int section_count;
    range_t code;
    range_t imports;
    addresses_t setjmp;
} program_t;

typedef struct {
    const program_t *program;
    bool mapped;
} view_t;

void program_open(program_t *program, task_t *task, const char *path);
bool program_is_code(const section_t *section);
bool program_in_code(const program_t *program, uint32_t address);
range_t program_directory(const program_t *program, int number);

const uint8_t *view_read(const view_t *view, uint32_t address, size_t size, size_t *got);
bool view_number(const view_t *view, uint32_t address, uint32_t *number);
uint32_t view_number_or_zero(const view_t *view, uint32_t address);
bool view_matches(const view_t *view, uint32_t address, const void *bytes, size_t size);
uint32_t number_at(const uint8_t *bytes);

#endif
