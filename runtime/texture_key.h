#ifndef SR_TEXTURE_KEY_H
#define SR_TEXTURE_KEY_H

#include <stddef.h>
#include <stdint.h>

#define TEXTURE_DXT1 0x31545844u
#define TEXTURE_DXT3 0x33545844u
#define TEXTURE_RGB 21u
#define TEXTURE_NAMES "textures.names"
#define TEXTURE_PACKS "packs"
#define TEXTURE_LEAST 8
#define TEXTURE_ENLARGED 32

uint32_t texture_level_size(uint32_t width, uint32_t height, uint32_t format, uint32_t level);
uint64_t texture_key(uint32_t width, uint32_t height, uint32_t format, const void *data, uint32_t pitch);

#endif
