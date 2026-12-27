#ifndef SR_TEXTURE_KEY_H
#define SR_TEXTURE_KEY_H

#include <stdint.h>

#define SHARP_FILE "textures.sharp"
#define SHARP_MAGIC 0x31545253u
#define SHARP_DXT1 0x31545844u
#define SHARP_DXT3 0x33545844u

typedef struct {
    uint32_t magic, count, whole, reserved;
} sharp_header_t;

typedef struct {
    uint64_t key, place;
    uint32_t width, height, format, levels, size, reserved;
} sharp_entry_t;

uint32_t texture_level_size(uint32_t width, uint32_t height, uint32_t format, uint32_t level);
uint64_t texture_key(uint32_t width, uint32_t height, uint32_t format, const void *blocks, uint32_t pitch);

#endif
