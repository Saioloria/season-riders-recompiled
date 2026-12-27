#ifndef SR_TEXTURE_FILE_H
#define SR_TEXTURE_FILE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "texture_key.h"

typedef struct {
    uint32_t width, height, levels, format;
    const uint8_t *data;
    size_t size;
    bool solid;
} texture_file_t;

bool texture_file_find(const void *file, size_t size, texture_file_t *texture);
uint8_t *texture_file_pixels(const texture_file_t *texture, bool *see_through);
uint8_t *texture_file_make(const uint8_t *pixels, uint32_t width, uint32_t height, bool see_through, size_t *size);

#endif
