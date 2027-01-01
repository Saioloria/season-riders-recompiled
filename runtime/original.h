#ifndef SR_ORIGINAL_H
#define SR_ORIGINAL_H

#include <stdint.h>

#include "recomp_types.h"

typedef struct {
    const char *name;
    uint32_t address;
    int every;
    unsigned calls, compared, disturbed, values, different;
} comparison_t;

void original_install(void);
void original_compare(comparison_t *comparison, recomp_func_t lifted);
void original_report(const comparison_t *comparison);

#endif
