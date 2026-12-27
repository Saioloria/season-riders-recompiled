#ifndef SR_RECOMP_TRACER_H
#define SR_RECOMP_TRACER_H

#include "decode.h"

typedef struct {
    const program_t *program;
    task_t *task;
    view_t view;
    decoder_t decoder;
    range_t range;
    bool *starts;
    uint32_t *seen, stamp;
    addresses_t pending, held, arms;
} tracer_t;

typedef struct {
    addresses_t reached, outside;
    uint32_t end;
    bool clean;
} walk_t;

void tracer_open(tracer_t *tracer, const program_t *program);
walk_t trace(tracer_t *tracer, uint32_t start, const addresses_t *more);
void trace_give(walk_t *walk);
void find_splits(tracer_t *tracer, const addresses_t *starts, addresses_t *splits);

#endif
