#include "textures.h"

#include <SDL3/SDL.h>
#include <string.h>

#include "archive.h"
#include "log.h"
#include "sharpen_gpu.h"
#include "texture_key.h"

#pragma warning(push, 0)
#define STB_DXT_IMPLEMENTATION
#include "stb_dxt.h"
#pragma warning(pop)

#define DDS_HEADER 128
#define DDS_HEIGHT 12
#define DDS_LEVELS 28
#define DDS_FORMAT 84
#define LEAST 64
#define LARGEST 2048
#define SMALL 256
#define MOST_LEVELS 14
#define OPAQUE_FROM 250

typedef struct {
    int width, height, levels;
    Uint32 format;
    const Uint8 *data;
    size_t size;
} dds_t;

static const char *const left_out[] = {"Arial", "Cambria", "Debug", "Dev_", "GUI", "LightMap", "Collision", "Add", "Reference", "WaterInMotion"};

static Uint32 number_at(const Uint8 *bytes)
{
    return SDL_Swap32LE(*(const Uint32 *)bytes);
}

static bool is_mask(const char *name)
{
    int numbers = 0;
    for (const char *at = name; (at = strchr(at, '_')) != NULL;) {
        at++;
        size_t digits = strspn(at, "0123456789");
        numbers = digits && (at[digits] == '_' || at[digits] == '.') ? numbers + 1 : 0;
    }
    return numbers >= 3;
}

static bool is_wanted(const char *path)
{
    const char *name = strrchr(path, '\\'), *ending = strrchr(path, '.');
    name = name ? name + 1 : path;
    if (!ending || SDL_strcasecmp(ending, ".pte") || is_mask(name))
        return false;
    for (size_t i = 0; i < SDL_arraysize(left_out); i++)
        if (!strncmp(name, left_out[i], strlen(left_out[i])))
            return false;
    return true;
}

static bool find_dds(const Uint8 *file, size_t size, dds_t *dds)
{
    size_t at = 0;
    while (at + DDS_HEADER < size && memcmp(file + at, "DDS ", 4))
        at++;
    if (at + DDS_HEADER >= size)
        return false;
    const Uint8 *header = file + at;
    *dds = (dds_t){.height = (int)number_at(header + DDS_HEIGHT), .width = (int)number_at(header + DDS_HEIGHT + 4), .levels = (int)number_at(header + DDS_LEVELS),
                   .format = number_at(header + DDS_FORMAT), .data = header + DDS_HEADER, .size = size - at - DDS_HEADER};
    bool even = dds->width > 0 && dds->height > 0 && !(dds->width & (dds->width - 1)) && !(dds->height & (dds->height - 1));
    size_t needed = 0;
    for (int i = 0; even && i < SDL_max(dds->levels, 1); i++)
        needed += texture_level_size((Uint32)dds->width, (Uint32)dds->height, dds->format, (Uint32)i);
    return even && (dds->format == SHARP_DXT1 || dds->format == SHARP_DXT3) && dds->levels <= MOST_LEVELS && needed <= dds->size &&
           SDL_min(dds->width, dds->height) >= LEAST && SDL_max(dds->width, dds->height) * 2 <= LARGEST;
}

static void read_colors(const Uint8 *block, bool three, Uint8 colors[4][4])
{
    int first = block[0] | block[1] << 8, second = block[2] | block[3] << 8;
    for (int i = 0; i < 2; i++) {
        int value = i ? second : first, red = value >> 11, green = value >> 5 & 63, blue = value & 31;
        colors[i][0] = (Uint8)(red << 3 | red >> 2);
        colors[i][1] = (Uint8)(green << 2 | green >> 4);
        colors[i][2] = (Uint8)(blue << 3 | blue >> 2);
        colors[i][3] = 255;
    }
    bool clear = three && first <= second;
    for (int c = 0; c < 3; c++) {
        colors[2][c] = (Uint8)(clear ? (colors[0][c] + colors[1][c]) / 2 : (2 * colors[0][c] + colors[1][c]) / 3);
        colors[3][c] = (Uint8)(clear ? 0 : (colors[0][c] + 2 * colors[1][c]) / 3);
    }
    colors[2][3] = 255;
    colors[3][3] = clear ? 0 : 255;
}

static bool unpack(const dds_t *dds, Uint8 *pixels)
{
    bool see_through = false, first = dds->format == SHARP_DXT1;
    const Uint8 *block = dds->data;
    for (int y = 0; y < dds->height; y += 4)
        for (int x = 0; x < dds->width; x += 4, block += first ? 8 : 16) {
            const Uint8 *color = first ? block : block + 8;
            Uint8 colors[4][4];
            read_colors(color, first, colors);
            for (int i = 0; i < 16; i++) {
                Uint8 *pixel = pixels + ((size_t)(y + i / 4) * dds->width + x + i % 4) * 4;
                memcpy(pixel, colors[color[4 + i / 4] >> i % 4 * 2 & 3], 4);
                if (!first)
                    pixel[3] = (Uint8)((block[i / 2] >> i % 2 * 4 & 15) * 17);
                see_through |= pixel[3] < OPAQUE_FROM;
            }
        }
    return see_through;
}

static Uint8 *pack(const Uint8 *pixels, int width, int height, Uint32 format, Uint8 *to)
{
    for (int y = 0; y < height; y += 4)
        for (int x = 0; x < width; x += 4) {
            Uint8 tile[64];
            for (int i = 0; i < 16; i++)
                memcpy(tile + i * 4, pixels + ((size_t)(y + i / 4) * width + x + i % 4) * 4, 4);
            if (format == SHARP_DXT3) {
                for (int i = 0; i < 8; i++)
                    to[i] = (Uint8)((tile[i * 8 + 3] + 8) / 17 | ((tile[i * 8 + 7] + 8) / 17) << 4);
                to += 8;
            }
            for (int i = 0; i < 16; i++)
                tile[i * 4 + 3] = 255;
            stb_compress_dxt_block(to, tile, 0, STB_DXT_HIGHQUAL);
            to += 8;
        }
    return to;
}

static void halve(const Uint8 *from, int width, int height, Uint8 *to)
{
    for (int y = 0; y < height / 2; y++)
        for (int x = 0; x < width / 2; x++)
            for (int c = 0; c < 4; c++) {
                const Uint8 *at = from + ((size_t)y * 2 * width + x * 2) * 4 + c;
                to[((size_t)y * (width / 2) + x) * 4 + c] = (Uint8)((at[0] + at[4] + at[width * 4] + at[width * 4 + 4] + 2) / 4);
            }
}

static bool sharpen_pixels(const Uint8 *pixels, const dds_t *dds, int times, bool see_through, Uint8 *sharp)
{
    size_t small = (size_t)dds->width * dds->height, large = small * times * times;
    if (!sharpen_gpu(pixels, dds->width, dds->height, times, sharp))
        return false;
    if (!see_through)
        return true;
    Uint8 *alpha = SDL_malloc(small * 4), *sharp_alpha = SDL_malloc(large * 4);
    bool ok = alpha && sharp_alpha;
    for (size_t i = 0; ok && i < small; i++)
        alpha[i * 4] = alpha[i * 4 + 1] = alpha[i * 4 + 2] = pixels[i * 4 + 3];
    ok = ok && sharpen_gpu(alpha, dds->width, dds->height, times, sharp_alpha);
    for (size_t i = 0; ok && i < large; i++)
        sharp[i * 4 + 3] = sharp_alpha[i * 4 + 1];
    SDL_free(alpha);
    SDL_free(sharp_alpha);
    return ok;
}

static Uint8 *make_one(const dds_t *dds, sharp_entry_t *entry)
{
    int times = SDL_max(dds->width, dds->height) <= SMALL ? 4 : 2, width = dds->width * times, height = dds->height * times, extra = times == 4 ? 2 : 1;
    int levels = SDL_max(dds->levels, 1);
    size_t size = 0, old = 0;
    for (int i = 0; i < extra; i++)
        size += texture_level_size((Uint32)width, (Uint32)height, dds->format, (Uint32)i);
    for (int i = 0; i < levels; i++)
        old += texture_level_size((Uint32)dds->width, (Uint32)dds->height, dds->format, (Uint32)i);
    Uint8 *pixels = SDL_malloc((size_t)dds->width * dds->height * 4), *sharp = SDL_malloc((size_t)width * height * 4), *packed = SDL_malloc(size + old);
    bool ok = pixels && sharp && packed;
    if (ok) {
        bool see_through = unpack(dds, pixels);
        ok = (!see_through || dds->format == SHARP_DXT3) && sharpen_pixels(pixels, dds, times, see_through, sharp);
        Uint8 *to = packed;
        for (int i = 0; ok && i < extra; i++) {
            to = pack(sharp, width >> i, height >> i, dds->format, to);
            if (i + 1 < extra)
                halve(sharp, width >> i, height >> i, sharp);
        }
        if (ok)
            memcpy(to, dds->data, old);
    }
    *entry = (sharp_entry_t){.key = texture_key((Uint32)dds->width, (Uint32)dds->height, dds->format, dds->data,
                                                texture_level_size((Uint32)dds->width, 4, dds->format, 0)),
                             .width = (Uint32)width, .height = (Uint32)height, .format = dds->format, .levels = (Uint32)(levels + extra), .size = (Uint32)(size + old)};
    SDL_free(pixels);
    SDL_free(sharp);
    if (!ok)
        SDL_free(packed);
    return ok ? packed : NULL;
}

static bool is_known(const sharp_entry_t *entries, Uint32 count, Uint64 key)
{
    for (Uint32 i = 0; i < count; i++)
        if (entries[i].key == key)
            return true;
    return false;
}

static bool write_all(archive_t *archive, SDL_IOStream *file, textures_progress_t progress)
{
    int whole = 0, done = 0;
    for (int i = 0; i < archive->count; i++)
        whole += is_wanted(archive_name(archive, i));
    size_t table = sizeof(sharp_header_t) + (size_t)whole * sizeof(sharp_entry_t);
    sharp_entry_t *entries = SDL_calloc((size_t)whole + 1, sizeof *entries);
    sharp_header_t header = {.magic = SHARP_MAGIC};
    Uint64 place = table;
    bool ok = entries && SDL_SeekIO(file, (Sint64)table, SDL_IO_SEEK_SET) >= 0;
    for (int i = 0; ok && i < archive->count; i++) {
        if (!is_wanted(archive_name(archive, i)))
            continue;
        size_t size;
        dds_t dds;
        sharp_entry_t entry;
        Uint64 began = SDL_GetTicks();
        Uint8 *data = archive_read(archive, i, &size);
        if (data && find_dds(data, size, &dds)) {
            Uint8 *packed = make_one(&dds, &entry);
            entry.place = place;
            if (packed && !is_known(entries, header.count, entry.key)) {
                ok = SDL_WriteIO(file, packed, entry.size) == entry.size;
                entries[header.count++] = entry;
                place += entry.size;
            }
            SDL_free(packed);
        }
        SDL_free(data);
        progress(++done, whole);
        SDL_Delay((Uint32)SDL_min(SDL_GetTicks() - began, 400));
    }
    header.whole = (Uint32)whole;
    ok = ok && SDL_SeekIO(file, 0, SDL_IO_SEEK_SET) == 0 && SDL_WriteIO(file, &header, sizeof header) == sizeof header &&
         SDL_WriteIO(file, entries, header.count * sizeof *entries) == header.count * sizeof *entries;
    log_line("%u textures sharpened, %u MB", header.count, (unsigned)(place >> 20));
    SDL_free(entries);
    return ok && header.count > 0;
}

bool textures_make(const char *folder, textures_progress_t progress)
{
    char from[600], part[600], to[600];
    archive_t archive;
    SDL_snprintf(from, sizeof from, "%s\\data.csa", folder);
    SDL_snprintf(part, sizeof part, "%s\\" SHARP_FILE ".part", folder);
    SDL_snprintf(to, sizeof to, "%s\\" SHARP_FILE, folder);
    if (!archive_open(&archive, from))
        return false;
    SDL_IOStream *file = SDL_IOFromFile(part, "wb");
    bool ok = file && write_all(&archive, file, progress);
    if (file)
        ok = SDL_CloseIO(file) && ok;
    archive_close(&archive);
    if (!ok || !SDL_RenamePath(part, to)) {
        log_line("no sharp textures: %s", SDL_GetError());
        SDL_RemovePath(part);
        return false;
    }
    return true;
}
