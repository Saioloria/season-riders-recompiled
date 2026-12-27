#ifndef SR_RECOMP_BODY_H
#define SR_RECOMP_BODY_H

#include "lift.h"
#include "tracer.h"

typedef struct {
    const char *name;
    uint32_t address;
    const walk_t *walk;
    const addresses_t *resumes, *aliases;
    int frame_offset;
} body_t;

typedef struct {
    tracer_t *tracer;
    lifter_t lifter;
    uint32_t *member, *leader, *target, stamp;
    const instruction_t **code;
    size_t count, room;
    addresses_t arms, cases;
} writer_t;

void writer_open(writer_t *writer, tracer_t *tracer, const bool *lifted);
void write_body(writer_t *writer, const body_t *body, addresses_t *outside);
void write_alias(writer_t *writer, uint32_t address, const char *host);

#endif
