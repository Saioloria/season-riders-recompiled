#include "saves.h"

#include <string.h>

#include "downloads.h"
#include "games.h"
#include "log.h"
#include "platform.h"

#define ENDING ".sav"
#define PACKED_ENDING ".zip"
#define BACKUPS "Backup"
#define SMALLEST 1024
#define LARGEST (32 << 20)
#define NEWEST_FORMAT 1000
#define FEWEST_MARKS 50
#define MOST_COPIES 1000
#define ENTRIES (GAMES * SAVES)
#define LOCAL_SIZE 30
#define ENTRY_SIZE 46
#define END_SIZE 22
#define VERSION 20
#define UTF8_NAME 0x800

typedef struct {
    int game, save;
} place_t;

typedef struct {
    char name[128];
    Uint32 sum, size, offset;
    Uint32 time;
} packed_t;

static Uint32 number_at(const Uint8 *bytes)
{
    return bytes[0] | (Uint32)bytes[1] << 8 | (Uint32)bytes[2] << 16 | (Uint32)bytes[3] << 24;
}

static void put(Uint8 *bytes, Uint32 value, int size)
{
    for (int i = 0; i < size; i++)
        bytes[i] = (Uint8)(value >> 8 * i);
}

static bool ends_with(const char *name, const char *ending)
{
    size_t length = strlen(name), size = strlen(ending);
    return length > size && !SDL_strcasecmp(name + length - size, ending);
}

int saves_game_of(const void *data, size_t size)
{
    const Uint8 *bytes = data;
    int marks[GAMES] = {0}, best = 0, second = 0;
    if (!data || size < SMALLEST || size > LARGEST || number_at(bytes) >= NEWEST_FORMAT || number_at(bytes + 8) != 0xFFFFFFFFu)
        return -1;
    for (size_t i = 0; i + 2 < size; i++)
        if (bytes[i] == 'E' && bytes[i + 2] == '_' && bytes[i + 1] >= '1' && bytes[i + 1] < '1' + GAMES)
            marks[bytes[i + 1] - '1']++;
    for (int i = 1; i < GAMES; i++)
        if (marks[i] > marks[best])
            best = i;
    for (int i = 0; i < GAMES; i++)
        if (i != best && marks[i] > second)
            second = marks[i];
    return marks[best] >= FEWEST_MARKS && marks[best] > 2 * second ? best : -1;
}

static bool same_content(const char *path, const void *bytes, size_t size)
{
    size_t there = 0;
    void *old = SDL_LoadFile(path, &there);
    bool same = old && there == size && !memcmp(old, bytes, size);
    SDL_free(old);
    return same;
}

static void take(import_t *result, const char *name, const void *bytes, size_t size, SDL_Time time)
{
    char path[1024], own[56];
    int number = saves_game_of(bytes, size);
    if (number < 0) {
        result->foreign++;
        log_line("import: %s is not a saved game", name);
        return;
    }
    const game_t *game = &games[number];
    if (!game->title[0] || !game->saves_folder[0]) {
        result->missing_game = number;
        return;
    }
    SDL_utf8strlcpy(own, name, SDL_min(sizeof own, strlen(name) - strlen(ENDING) + 1));
    result->game = number;
    for (int copy = 1; copy < MOST_COPIES; copy++) {
        SDL_snprintf(result->name, sizeof result->name, copy > 1 ? "%s %d" : "%s", own, copy);
        SDL_snprintf(path, sizeof path, "%s/%s" ENDING, game->saves_folder, result->name);
        if (SDL_GetPathInfo(path, NULL)) {
            if (!same_content(path, bytes, size))
                continue;
            result->known++;
            return;
        }
        bool ok = download_write(path, bytes, size);
        if (ok && time)
            platform_set_time(path, time);
        ok ? result->taken++ : result->failed++;
        log_line("import: a saved game of %s: %s", game->id, ok ? "ok" : SDL_GetError());
        return;
    }
    result->failed++;
}

static const char *own_part(const char *path)
{
    const char *part = path;
    for (const char *c = path; *c; c++)
        if (*c == '/' || *c == '\\')
            part = c + 1;
    return part;
}

static bool take_packed(void *data, const entry_t *entry, const void *bytes)
{
    const char *name = own_part(entry->name);
    if (ends_with(name, ENDING) && strncmp(name, "._", 2) && !strstr(entry->name, BACKUPS "/"))
        take(data, name, bytes, entry->size, entry->time);
    return true;
}

import_t saves_import(const char *const *files, int count)
{
    import_t result = {.game = -1, .missing_game = -1};
    for (int i = 0; i < count; i++) {
        SDL_PathInfo info;
        size_t size = 0;
        if (ends_with(files[i], PACKED_ENDING)) {
            int before = result.taken + result.known + result.foreign + result.failed;
            bool ok = download_unpack(files[i], take_packed, &result);
            if (!ok || (before == result.taken + result.known + result.foreign + result.failed && result.missing_game < 0))
                result.foreign++;
            continue;
        }
        bool there = SDL_GetPathInfo(files[i], &info) && info.type == SDL_PATHTYPE_FILE;
        void *bytes = there && info.size <= LARGEST && ends_with(files[i], ENDING) ? SDL_LoadFile(files[i], &size) : NULL;
        if (bytes)
            take(&result, own_part(files[i]), bytes, size, info.modify_time);
        else
            result.foreign++;
        SDL_free(bytes);
    }
    log_line("import: %d new, %d known, %d foreign, %d failed", result.taken, result.known, result.foreign, result.failed);
    return result;
}

static Uint32 packed_time(SDL_Time time)
{
    SDL_DateTime date;
    if (!SDL_TimeToDateTime(time, &date, true) || date.year < 1980 || date.year > 2107)
        return 1 << 21 | 1 << 16;
    return (Uint32)(date.year - 1980) << 25 | (Uint32)date.month << 21 | (Uint32)date.day << 16 | (Uint32)date.hour << 11 |
           (Uint32)date.minute << 5 | (Uint32)date.second / 2;
}

static void put_common(Uint8 *at, const packed_t *file)
{
    put(at, VERSION, 2);
    put(at + 2, UTF8_NAME, 2);
    put(at + 6, file->time, 4);
    put(at + 10, file->sum, 4);
    put(at + 14, file->size, 4);
    put(at + 18, file->size, 4);
    put(at + 22, (Uint32)strlen(file->name), 2);
}

static bool write_file(SDL_IOStream *stream, packed_t *file, const void *bytes)
{
    Uint8 head[LOCAL_SIZE] = {'P', 'K', 3, 4};
    size_t length = strlen(file->name);
    put_common(head + 4, file);
    return SDL_WriteIO(stream, head, sizeof head) == sizeof head && SDL_WriteIO(stream, file->name, length) == length &&
           SDL_WriteIO(stream, bytes, file->size) == file->size;
}

static bool write_list(SDL_IOStream *stream, const packed_t *files, int count, Uint32 offset)
{
    Uint32 size = 0;
    for (int i = 0; i < count; i++) {
        Uint8 entry[ENTRY_SIZE] = {'P', 'K', 1, 2, VERSION};
        size_t length = strlen(files[i].name);
        put_common(entry + 6, &files[i]);
        put(entry + 42, files[i].offset, 4);
        if (SDL_WriteIO(stream, entry, sizeof entry) != sizeof entry || SDL_WriteIO(stream, files[i].name, length) != length)
            return false;
        size += (Uint32)(sizeof entry + length);
    }
    Uint8 end[END_SIZE] = {'P', 'K', 5, 6};
    put(end + 8, (Uint32)count, 2);
    put(end + 10, (Uint32)count, 2);
    put(end + 12, size, 4);
    put(end + 16, offset, 4);
    return SDL_WriteIO(stream, end, sizeof end) == sizeof end;
}

static int write_archive(SDL_IOStream *stream)
{
    static packed_t files[ENTRIES];
    char path[1024];
    int count = 0;
    Uint32 offset = 0;
    for (int i = 0; i < ENTRIES; i++) {
        const game_t *game = &games[i / SAVES];
        const save_t *save = &game->saves[i % SAVES];
        size_t size = 0;
        if (i % SAVES >= game->save_count)
            continue;
        SDL_snprintf(path, sizeof path, "%s/%s" ENDING, game->saves_folder, save->name);
        void *bytes = SDL_LoadFile(path, &size);
        packed_t *file = &files[count];
        if (!bytes || size > LARGEST) {
            SDL_free(bytes);
            return -1;
        }
        *file = (packed_t){.sum = SDL_crc32(0, bytes, size), .size = (Uint32)size, .offset = offset, .time = packed_time(save->time)};
        SDL_snprintf(file->name, sizeof file->name, "%s/%s" ENDING, game->id, save->name);
        bool ok = write_file(stream, file, bytes);
        SDL_free(bytes);
        if (!ok)
            return -1;
        offset += LOCAL_SIZE + (Uint32)strlen(file->name) + file->size;
        count++;
    }
    return count && write_list(stream, files, count, offset) ? count : -1;
}

int saves_export(char *path, size_t room)
{
    char part[1110];
    if (!ends_with(path, PACKED_ENDING))
        SDL_strlcat(path, PACKED_ENDING, room);
    SDL_snprintf(part, sizeof part, "%s.part", path);
    SDL_IOStream *stream = SDL_IOFromFile(part, "wb");
    int count = stream ? write_archive(stream) : -1;
    if (stream && !SDL_CloseIO(stream))
        count = -1;
    if (count > 0 && !SDL_RenamePath(part, path))
        count = -1;
    if (count <= 0 && stream)
        SDL_RemovePath(part);
    log_line("export: %d saved games%s%s", count, count > 0 ? "" : ", ", count > 0 ? "" : SDL_GetError());
    return SDL_max(count, 0);
}

void saves_file_name(char *name, size_t size)
{
    SDL_DateTime date = {0};
    SDL_Time now;
    if (SDL_GetCurrentTime(&now))
        SDL_TimeToDateTime(now, &date, true);
    SDL_snprintf(name, size, "Season Riders %04d-%02d-%02d" PACKED_ENDING, date.year, date.month, date.day);
}
