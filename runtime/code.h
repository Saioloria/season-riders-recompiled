#ifndef SR_CODE_H
#define SR_CODE_H

#include <stdbool.h>
#include <stdint.h>

#include "engine_info.h"
#include "recomp_types.h"

#define CODE_VERSION 2
#define CODE_ENTRY "season_riders_code"

typedef struct {
    recomp_func_t lifted;
    uint32_t address;
} code_hook_t;

typedef struct {
    uint32_t version, info_size, hook_count, function_count, host;
    const engine_info_t *info;
    const code_hook_t *hooks;
    const recomp_dispatch_entry_t *functions;
} code_t;

bool code_load(const char *path);
recomp_func_t code_find(uint32_t address);

#endif
