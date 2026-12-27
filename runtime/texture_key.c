#include "texture_key.h"

#define SAMPLES 128
#define STRIDE 37

static uint32_t unit_size(uint32_t format)
{
    return format == TEXTURE_RGB ? 4 : format == TEXTURE_DXT1 ? 8 : 16;
}

static uint32_t units(uint32_t size, uint32_t format)
{
    return format == TEXTURE_RGB ? (size ? size : 1) : size < 4 ? 1 : (size + 3) / 4;
}

uint32_t texture_level_size(uint32_t width, uint32_t height, uint32_t format, uint32_t level)
{
    return units(width >> level, format) * units(height >> level, format) * unit_size(format);
}

static uint64_t add(uint64_t key, const uint8_t *bytes, uint32_t count)
{
    for (uint32_t i = 0; i < count; i++)
        key = (key ^ bytes[i]) * 0x100000001B3ull;
    return key;
}

uint64_t texture_key(uint32_t width, uint32_t height, uint32_t format, const void *data, uint32_t pitch)
{
    const uint32_t size[] = {width, height, format}, across = units(width, format), down = units(height, format), bytes = unit_size(format);
    uint64_t key = add(0xCBF29CE484222325ull, (const uint8_t *)size, sizeof size);
    for (uint32_t i = 0; i < SAMPLES; i++)
        key = add(key, (const uint8_t *)data + (size_t)(i * down / SAMPLES) * pitch + (size_t)(i * STRIDE % across) * bytes, bytes);
    return key;
}
