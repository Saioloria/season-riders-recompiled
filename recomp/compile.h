#ifndef SR_RECOMP_COMPILE_H
#define SR_RECOMP_COMPILE_H

#include <stdbool.h>
#include <stdint.h>

#include "known.h"

typedef struct {
    const char *folder, *compiler, *host, *toolkit, *runtime;
    int jobs;
    void (*progress)(float part, void *data);
    void *data;
} compile_t;

uint32_t compile_stamp(const char *host);
bool compile_is_current(const char *folder, const char *host);
bool compile_library(const compile_t *job, problem_t *problem);

#endif
