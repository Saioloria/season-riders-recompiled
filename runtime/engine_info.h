#ifndef SR_ENGINE_INFO_H
#define SR_ENGINE_INFO_H

#include <stdint.h>

typedef struct {
    const char *engine;
    const char *form;
    const char *exe_name;
    uint8_t exe_sha256[32];
    uint32_t image_base;
    uint32_t entry_point;
    uint32_t fullscreen;
} engine_info_t;

extern const engine_info_t engine_info;

#endif
