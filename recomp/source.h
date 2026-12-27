#ifndef SR_RECOMP_SOURCE_H
#define SR_RECOMP_SOURCE_H

#include "known.h"

#define SOURCE_EXE "PXStudioEngine.exe"
#define SOURCE_PATCHED_EXE "PXStudioEngine.patched.exe"
#define SOURCE_ARCHIVE "data.csa"

typedef void (*source_progress_t)(float part, void *data);

typedef struct {
    const char *source, *orig, *config;
    source_progress_t progress;
    void *data;
} source_t;

bool source_unpack(const source_t *job, known_t *known, problem_t *problem);

#endif
