#ifndef SR_RECOMP_FUNCTION_H
#define SR_RECOMP_FUNCTION_H

#include "decode.h"

enum {
    QUEUED = 1,
    COVERED = 2,
    INSIDE = 4,
    ALIAS = 8,
    WEAK = 16,
    SEED = 32,
    RESUMES = 64,
    TABLE_TARGET = 128,
    FOUND = 256,
    LOADED = 512,
    CALLED = 1024,
    KEPT = 2048,
    ARM = 4096,
    HANDLER = 8192,
    LISTED = 16384
};

typedef struct {
    uint32_t address, size;
    bool alias, gone;
    const instruction_t **code;
    size_t count;
    addresses_t calls, arms;
    range_t *tables;
    size_t table_count;
    const instruction_t **body;
    size_t body_count;
    bool walked;
} function_t;

typedef struct {
    const program_t *program;
    task_t *task;
    view_t view;
    decoder_t decoder;
    range_t range;
    uint16_t *marks;
    uint32_t *owner, *place, *first, *second, stamp;
    function_t *functions;
    size_t count, room;
    addresses_t queue;
} finder_t;

bool has_mark(const finder_t *finder, uint32_t address, unsigned marks);
void set_mark(finder_t *finder, uint32_t address, unsigned marks);
void clear_marks(finder_t *finder, unsigned marks);
function_t *function_at(finder_t *finder, uint32_t address);

function_t *function_add(finder_t *finder, uint32_t address, bool alias);
bool looks_like_code(finder_t *finder, uint32_t address);

void drop_misplaced(finder_t *finder);

#endif
