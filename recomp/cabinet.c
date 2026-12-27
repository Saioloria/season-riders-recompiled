// From pcrecomp, https://github.com/sp00nznet/pcrecomp, tools/assets/isextract.py
// Copyright (c) 2026 sp00nz. License: MIT, see pcrecomp/LICENSE. Changed for this project on 2026-12-27.
#include "cabinet.h"

#include <string.h>

#include "digest.h"
#include "files.h"
#include "inflate.h"
#include "known.h"

#define SIGNATURE 0x28635349u
#define GROUPS 71
#define VOLUMES 32
#define FILE_SIZE 0x57
#define LARGEST_FILES 100000
#define CHUNK 65536
#define SPLIT 1
#define OBFUSCATED 2
#define COMPRESSED 4
#define INVALID 8

typedef struct {
    SDL_IOStream *stream;
    uint32_t first;
} volume_t;

struct cabinet {
    uint8_t *header;
    size_t header_size;
    uint32_t table, records, base;
    int files, volumes;
    volume_t volume[VOLUMES];
    char problem[256];
};

static const uint8_t *at(const cabinet_t *cabinet, uint64_t place, size_t size)
{
    static const uint8_t nothing[FILE_SIZE] = {0};
    return place + size <= cabinet->header_size ? cabinet->header + place : nothing;
}

static uint32_t word(const cabinet_t *cabinet, uint64_t place)
{
    return files_number(at(cabinet, place, 4), 4);
}

static const char *text(const cabinet_t *cabinet, uint64_t place)
{
    return place < cabinet->header_size && memchr(cabinet->header + place, 0, cabinet->header_size - (size_t)place) ? (const char *)cabinet->header + place : "";
}

static void open_volumes(cabinet_t *cabinet, const char *folder)
{
    for (int i = 0; i < VOLUMES; i++) {
        uint8_t head[64];
        char *path = files_path("%s/data%d.cab", folder, i + 1);
        SDL_IOStream *stream = SDL_IOFromFile(path, "rb");
        SDL_free(path);
        if (!stream)
            return;
        if (SDL_ReadIO(stream, head, sizeof head) != sizeof head) {
            SDL_CloseIO(stream);
            return;
        }
        cabinet->volume[cabinet->volumes++] = (volume_t){stream, files_number(head + 28, 4)};
    }
}

cabinet_t *cabinet_open(const char *folder)
{
    cabinet_t *cabinet = SDL_calloc(1, sizeof *cabinet);
    char *path = files_path("%s/data1.hdr", folder);
    cabinet->header = (uint8_t *)files_read(path, &cabinet->header_size);
    SDL_free(path);
    open_volumes(cabinet, folder);
    uint32_t major = word(cabinet, 4) >> 12 & 15;
    if (!cabinet->header || word(cabinet, 0) != SIGNATURE || !cabinet->volumes || major <= 5) {
        SDL_snprintf(cabinet->problem, sizeof cabinet->problem, "the installer is not of the expected kind (version %u, %d parts)", (unsigned)major, cabinet->volumes);
        return cabinet;
    }
    cabinet->base = word(cabinet, 12);
    cabinet->table = cabinet->base + word(cabinet, cabinet->base + 0x0Cu);
    cabinet->files = (int)SDL_min(word(cabinet, cabinet->base + 0x28u), LARGEST_FILES);
    cabinet->records = cabinet->table + word(cabinet, cabinet->base + 0x2Cu);
    return cabinet;
}

void cabinet_close(cabinet_t *cabinet)
{
    for (int i = 0; cabinet && i < cabinet->volumes; i++)
        SDL_CloseIO(cabinet->volume[i].stream);
    if (cabinet)
        SDL_free(cabinet->header);
    SDL_free(cabinet);
}

const char *cabinet_problem(const cabinet_t *cabinet)
{
    return cabinet->problem;
}

int cabinet_count(const cabinet_t *cabinet)
{
    return cabinet->files;
}

static const uint8_t *record(const cabinet_t *cabinet, int file)
{
    return at(cabinet, cabinet->records + (uint64_t)file * FILE_SIZE, FILE_SIZE);
}

const char *cabinet_name(const cabinet_t *cabinet, int file)
{
    const uint8_t *entry = record(cabinet, file);
    return files_number(entry, 2) & INVALID ? "" : text(cabinet, (uint64_t)cabinet->table + files_number(entry + 0x3A, 4));
}

bool cabinet_group(const cabinet_t *cabinet, const char *name, int *first, int *last)
{
    for (int i = 0; i < GROUPS; i++) {
        uint32_t offset = word(cabinet, cabinet->base + 0x3Eu + (uint32_t)i * 4);
        if (!offset || strcmp(text(cabinet, (uint64_t)cabinet->base + word(cabinet, (uint64_t)cabinet->base + offset)), name))
            continue;
        uint64_t group = (uint64_t)cabinet->base + word(cabinet, (uint64_t)cabinet->base + offset + 4);
        *first = (int)word(cabinet, group + 0x16);
        *last = SDL_min((int)word(cabinet, group + 0x1A), cabinet->files - 1);
        return *first >= 0 && *first <= *last;
    }
    return false;
}

static SDL_IOStream *volume_of(cabinet_t *cabinet, int file, uint32_t number)
{
    if (number && number <= (uint32_t)cabinet->volumes)
        return cabinet->volume[number - 1].stream;
    SDL_IOStream *chosen = cabinet->volume[0].stream;
    for (int i = 0; i < cabinet->volumes; i++)
        if (cabinet->volume[i].first <= (uint32_t)file)
            chosen = cabinet->volume[i].stream;
    return chosen;
}

static bool read_part(SDL_IOStream *stream, uint8_t *data, size_t size, bool obfuscated, uint32_t *seed)
{
    if (SDL_ReadIO(stream, data, size) != size)
        return false;
    for (size_t i = 0; obfuscated && i < size; i++) {
        uint8_t byte = data[i] ^ 0xD5;
        data[i] = (uint8_t)((uint8_t)(byte >> 2 | byte << 6) - (*seed)++ % 0x47);
    }
    return true;
}

static bool copy_chunks(cabinet_t *cabinet, SDL_IOStream *stream, SDL_IOStream *out, const uint8_t *entry)
{
    static const uint8_t unknown[16] = {0};
    static uint8_t packed[CHUNK], chunk[CHUNK * 4];
    uint64_t size = files_number(entry + 2, 4) | (uint64_t)files_number(entry + 6, 4) << 32, written = 0;
    bool obfuscated = files_number(entry, 2) & OBFUSCATED;
    uint32_t seed = 0;
    uint8_t head[2], sum[16];
    digest_t digest;
    md5_start(&digest);
    while (written < size) {
        size_t made = 0;
        if (known_stopped() || !read_part(stream, head, 2, obfuscated, &seed))
            return false;
        size_t length = files_number(head, 2);
        if (!length || !read_part(stream, packed, length, obfuscated, &seed) || !inflate_block(packed, length, chunk, sizeof chunk, &made))
            return false;
        md5_add(&digest, chunk, made);
        if (SDL_WriteIO(out, chunk, made) != made) {
            SDL_snprintf(cabinet->problem, sizeof cabinet->problem, "cannot write: %s", SDL_GetError());
            return false;
        }
        written += made;
    }
    md5_end(&digest, sum);
    return written == size && (!memcmp(entry + 0x1A, unknown, 16) || !memcmp(entry + 0x1A, sum, 16));
}

bool cabinet_extract(cabinet_t *cabinet, int file, const char *path)
{
    const uint8_t *entry = record(cabinet, file);
    uint32_t flags = files_number(entry, 2);
    if (!(flags & COMPRESSED) || flags & (SPLIT | INVALID)) {
        SDL_snprintf(cabinet->problem, sizeof cabinet->problem, "%s is stored in a way that is not supported yet", cabinet_name(cabinet, file));
        return false;
    }
    uint64_t place = files_number(entry + 0x12, 4) | (uint64_t)files_number(entry + 0x16, 4) << 32;
    SDL_IOStream *stream = volume_of(cabinet, file, files_number(entry + 0x55, 2));
    SDL_IOStream *out = files_make_parent(path) ? SDL_IOFromFile(path, "wb") : NULL;
    bool ok = out && SDL_SeekIO(stream, (Sint64)place, SDL_IO_SEEK_SET) == (Sint64)place && copy_chunks(cabinet, stream, out, entry);
    ok = out && SDL_CloseIO(out) && ok;
    if (!ok && !cabinet->problem[0])
        SDL_snprintf(cabinet->problem, sizeof cabinet->problem, "%s is damaged", cabinet_name(cabinet, file));
    return ok;
}
