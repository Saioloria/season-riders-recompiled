#include "texture_file.h"

#include "system.h"

#include <stdlib.h>
#include <string.h>

#pragma warning(push, 0)
#define STB_DXT_IMPLEMENTATION
#include "stb_dxt.h"
#pragma warning(pop)

#define HEADER 128
#define WITHIN 512
#define LARGEST 8192
#define MOST_LEVELS 14
#define OPAQUE_FROM 250
#define DDS_MAGIC 0x20534444u
#define DDS_FLAGS 0x000A1007u
#define DDS_PIXELS 32u
#define DDS_ALPHA 1u
#define DDS_PACKED 4u
#define DDS_CAPS 0x00401008u

typedef struct {
    uint32_t magic, size, flags, height, width, pitch, depth, levels, unused[11];
    uint32_t pixel_size, pixel_flags, format, bits, red, green, blue, alpha, caps, more_caps[4];
} header_t;

static uint32_t kind_of(const header_t *header)
{
    if (header->pixel_flags & DDS_PACKED)
        return header->format == TEXTURE_DXT1 || header->format == TEXTURE_DXT3 ? header->format : 0;
    return header->bits == 32 && header->red == 0xFF0000 && header->green == 0xFF00 && header->blue == 0xFF ? TEXTURE_RGB : 0;
}

bool texture_file_find(const void *file, size_t size, texture_file_t *texture)
{
    const uint8_t *bytes = file;
    header_t header = {0};
    size_t at = 0, needed = 0;
    while (at < WITHIN && at + HEADER < size && memcmp(bytes + at, "DDS ", 4))
        at++;
    if (at + HEADER >= size || at == WITHIN)
        return false;
    memcpy(&header, bytes + at, sizeof header);
    *texture = (texture_file_t){header.width, header.height, header.levels ? header.levels : 1, kind_of(&header), bytes + at + HEADER, size - at - HEADER, false};
    texture->solid = texture->format == TEXTURE_RGB && (!(header.pixel_flags & DDS_ALPHA) || !header.alpha);
    if (!texture->format || !header.width || !header.height || header.width > LARGEST || header.height > LARGEST || texture->levels > MOST_LEVELS)
        return false;
    for (uint32_t i = 0; i < texture->levels; i++) {
        size_t level = texture_level_size(header.width, header.height, texture->format, i);
        if (needed + level > texture->size) {
            texture->levels = i;
            break;
        }
        needed += level;
    }
    return texture->levels > 0;
}

static void read_colors(const uint8_t *block, bool three, uint8_t colors[4][4])
{
    int first = block[0] | block[1] << 8, second = block[2] | block[3] << 8;
    for (int i = 0; i < 2; i++) {
        int value = i ? second : first, red = value >> 11, green = value >> 5 & 63, blue = value & 31;
        colors[i][0] = (uint8_t)(red << 3 | red >> 2);
        colors[i][1] = (uint8_t)(green << 2 | green >> 4);
        colors[i][2] = (uint8_t)(blue << 3 | blue >> 2);
        colors[i][3] = 255;
    }
    bool clear = three && first <= second;
    for (int c = 0; c < 3; c++) {
        colors[2][c] = (uint8_t)(clear ? (colors[0][c] + colors[1][c]) / 2 : (2 * colors[0][c] + colors[1][c]) / 3);
        colors[3][c] = (uint8_t)(clear ? 0 : (colors[0][c] + 2 * colors[1][c]) / 3);
    }
    colors[2][3] = 255;
    colors[3][3] = clear ? 0 : 255;
}

static void unpack_block(const uint8_t *block, bool first, uint8_t tile[64])
{
    const uint8_t *color = first ? block : block + 8;
    uint8_t colors[4][4];
    read_colors(color, first, colors);
    for (int i = 0; i < 16; i++) {
        memcpy(tile + i * 4, colors[color[4 + i / 4] >> i % 4 * 2 & 3], 4);
        if (!first)
            tile[i * 4 + 3] = (uint8_t)((block[i / 2] >> i % 2 * 4 & 15) * 17);
    }
}

uint8_t *texture_file_pixels(const texture_file_t *texture, bool *see_through)
{
    const uint32_t width = texture->width, height = texture->height;
    const bool first = texture->format == TEXTURE_DXT1;
    const uint8_t *from = texture->data;
    uint8_t *pixels = malloc((size_t)width * height * 4);
    *see_through = false;
    for (uint32_t i = 0; pixels && texture->format == TEXTURE_RGB && i < width * height; i++) {
        const uint8_t order[] = {from[i * 4 + 2], from[i * 4 + 1], from[i * 4], texture->solid ? 255 : from[i * 4 + 3]};
        memcpy(pixels + i * 4, order, 4);
    }
    for (uint32_t y = 0; pixels && texture->format != TEXTURE_RGB && y < height; y += 4)
        for (uint32_t x = 0; x < width; x += 4, from += first ? 8 : 16) {
            uint8_t tile[64];
            unpack_block(from, first, tile);
            for (uint32_t i = 0; i < 16; i++)
                if (x + i % 4 < width && y + i / 4 < height)
                    memcpy(pixels + ((size_t)(y + i / 4) * width + x + i % 4) * 4, tile + i * 4, 4);
        }
    for (size_t i = 0; pixels && i < (size_t)width * height && !*see_through; i++)
        *see_through = pixels[i * 4 + 3] < OPAQUE_FROM;
    return pixels;
}

static uint8_t *pack(const uint8_t *pixels, uint32_t width, uint32_t height, bool see_through, uint8_t *to)
{
    for (uint32_t y = 0; y < height; y += 4)
        for (uint32_t x = 0; x < width; x += 4) {
            uint8_t tile[64];
            for (uint32_t i = 0; i < 16; i++) {
                uint32_t u = min(x + i % 4, width - 1), v = min(y + i / 4, height - 1);
                memcpy(tile + i * 4, pixels + ((size_t)v * width + u) * 4, 4);
            }
            for (int i = 0; see_through && i < 8; i++)
                to[i] = (uint8_t)((tile[i * 8 + 3] + 8) / 17 | ((tile[i * 8 + 7] + 8) / 17) << 4);
            to += see_through ? 8 : 0;
            for (int i = 0; i < 16; i++)
                tile[i * 4 + 3] = 255;
            stb_compress_dxt_block(to, tile, 0, STB_DXT_HIGHQUAL);
            to += 8;
        }
    return to;
}

static void halve(uint8_t *pixels, uint32_t width, uint32_t height)
{
    const uint32_t across = max(width / 2, 1), down = max(height / 2, 1), right = width > 1 ? 4 : 0;
    const size_t below = height > 1 ? (size_t)width * 4 : 0;
    for (uint32_t y = 0; y < down; y++)
        for (uint32_t x = 0; x < across; x++) {
            const uint8_t *at = pixels + ((size_t)y * 2 * width + x * 2) * 4;
            const uint8_t *four[] = {at, at + right, at + below, at + right + below};
            uint32_t sum[4] = {0}, weight = four[0][3] + four[1][3] + four[2][3] + four[3][3];
            for (int i = 0; i < 4; i++)
                for (int c = 0; c < 4; c++)
                    sum[c] += c == 3 ? four[i][3] : four[i][c] * (weight ? four[i][3] : 1u);
            uint8_t *to = pixels + ((size_t)y * across + x) * 4;
            for (int c = 0; c < 3; c++)
                to[c] = (uint8_t)((sum[c] + (weight ? weight : 4) / 2) / (weight ? weight : 4));
            to[3] = (uint8_t)((sum[3] + 2) / 4);
        }
}

uint8_t *texture_file_make(const uint8_t *pixels, uint32_t width, uint32_t height, bool see_through, size_t *size)
{
    const uint32_t format = see_through ? TEXTURE_DXT3 : TEXTURE_DXT1;
    uint32_t levels = 1;
    while (max(width, height) >> levels && levels < MOST_LEVELS)
        levels++;
    *size = HEADER;
    for (uint32_t i = 0; i < levels; i++)
        *size += texture_level_size(width, height, format, i);
    uint8_t *file = malloc(*size), *copy = malloc((size_t)width * height * 4), *to = file ? file + HEADER : NULL;
    if (!file || !copy) {
        free(file);
        free(copy);
        return NULL;
    }
    const header_t header = {.magic = DDS_MAGIC, .size = 124, .flags = DDS_FLAGS, .height = height, .width = width,
                             .pitch = texture_level_size(width, height, format, 0), .levels = levels, .pixel_size = DDS_PIXELS,
                             .pixel_flags = DDS_PACKED, .format = format, .caps = DDS_CAPS};
    memcpy(file, &header, HEADER);
    memcpy(copy, pixels, (size_t)width * height * 4);
    for (uint32_t i = 0; i < levels; i++) {
        uint32_t across = max(width >> i, 1), down = max(height >> i, 1);
        to = pack(copy, across, down, see_through, to);
        halve(copy, across, down);
    }
    free(copy);
    return file;
}
