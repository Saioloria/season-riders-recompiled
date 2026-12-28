#include "textures.h"

#include <stdlib.h>
#include <string.h>

#include "archive.h"
#include "log.h"
#include "texture_file.h"

#define MOST_KEYS 16384
#define NAMES_START "# textures of the disc, 2\n"

static const char *const left_out[] = {"Arial", "Cambria", "Debug", "Dev_", "GUI", "LightMap", "Collision", "Add", "Reference", "WaterInMotion", "Sky", "sky_", "Mistcloud"};
static SDL_Thread *saver;
static SDL_AtomicInt saved, to_save, stopped;
static char save_folder[600];

static bool is_mask(const char *name)
{
    int numbers = 0;
    for (const char *at = name; (at = strchr(at, '_')) != NULL;) {
        at++;
        size_t digits = strspn(at, "0123456789");
        numbers = digits && (at[digits] == '_' || !at[digits]) ? numbers + 1 : 0;
    }
    return numbers >= 3;
}

static bool is_scenery(const char *name)
{
    for (size_t i = 0; i < SDL_arraysize(left_out); i++)
        if (!strncmp(name, left_out[i], strlen(left_out[i])))
            return false;
    return !is_mask(name);
}

static bool take_name(const char *path, char *name, size_t size)
{
    const char *start = strrchr(path, '\\'), *ending = strrchr(path, '.');
    start = start ? start + 1 : path;
    if (!ending || SDL_strcasecmp(ending, ".pte") || ending <= start || (size_t)(ending - start) >= size)
        return false;
    SDL_strlcpy(name, start, (size_t)(ending - start) + 1);
    return true;
}

static bool is_new(Uint64 *keys, int *count, Uint64 key)
{
    for (int i = 0; i < *count; i++)
        if (keys[i] == key)
            return false;
    if (*count < MOST_KEYS)
        keys[(*count)++] = key;
    return true;
}

static Uint64 key_of(const texture_file_t *file)
{
    Uint32 row = texture_level_size(file->width, file->format == TEXTURE_RGB ? 1 : 4, file->format, 0);
    return texture_key(file->width, file->height, file->format, file->data, row);
}

int textures_each(const char *folder, bool only_scenery, textures_each_t each, void *data)
{
    char path[700];
    archive_t archive;
    int count = 0, key_count = 0;
    Uint64 *keys = SDL_malloc(MOST_KEYS * sizeof *keys);
    SDL_snprintf(path, sizeof path, "%s/data.csa", folder);
    if (!keys || !archive_open(&archive, path)) {
        SDL_free(keys);
        return -1;
    }
    bool more = true;
    for (int i = 0; i < archive.count && more; i++) {
        game_texture_t texture = {0};
        texture_file_t file;
        size_t size;
        if (!take_name(archive_name(&archive, i), texture.name, sizeof texture.name) || (only_scenery && !is_scenery(texture.name)))
            continue;
        void *bytes = archive_read(&archive, i, &size);
        if (bytes && texture_file_find(bytes, size, &file) && SDL_max(file.width, file.height) >= (only_scenery ? TEXTURE_ENLARGED : TEXTURE_LEAST)) {
            texture.key = key_of(&file);
            texture.width = file.width;
            texture.height = file.height;
            if (is_new(keys, &key_count, texture.key)) {
                Uint8 *pixels = texture_file_pixels(&file, &texture.see_through);
                texture.pixels = pixels;
                more = pixels && each(data, &texture);
                free(pixels);
                count++;
            }
        }
        SDL_free(bytes);
    }
    archive_close(&archive);
    SDL_free(keys);
    return count;
}

bool textures_have_names(const char *folder)
{
    char path[700];
    char start[sizeof NAMES_START - 1];
    SDL_snprintf(path, sizeof path, "%s/" TEXTURE_NAMES, folder);
    SDL_IOStream *list = SDL_IOFromFile(path, "rb");
    bool current = list && SDL_ReadIO(list, start, sizeof start) == sizeof start && !memcmp(start, NAMES_START, sizeof start);
    if (list)
        SDL_CloseIO(list);
    return current;
}

bool textures_write_names(const char *folder)
{
    char path[700], part[700];
    archive_t archive;
    int count = 0;
    SDL_snprintf(path, sizeof path, "%s/data.csa", folder);
    if (!archive_open(&archive, path))
        return false;
    SDL_snprintf(path, sizeof path, "%s/" TEXTURE_NAMES, folder);
    SDL_snprintf(part, sizeof part, "%s.part", path);
    SDL_IOStream *list = SDL_IOFromFile(part, "wb");
    if (list)
        SDL_IOprintf(list, "%s", NAMES_START);
    for (int i = 0; list && i < archive.count; i++) {
        char name[96];
        texture_file_t file;
        size_t size;
        if (!take_name(archive_name(&archive, i), name, sizeof name))
            continue;
        void *bytes = archive_read(&archive, i, &size);
        if (bytes && texture_file_find(bytes, size, &file) && SDL_max(file.width, file.height) >= TEXTURE_LEAST) {
            SDL_IOprintf(list, "%016" SDL_PRIx64 " %s\t%ux%u\n", key_of(&file), name, file.width, file.height);
            count++;
        }
        SDL_free(bytes);
    }
    archive_close(&archive);
    bool ok = list && SDL_CloseIO(list) && count && SDL_RenamePath(part, path);
    log_line("textures: %d names of %s: %s", count, folder, ok ? "ok" : SDL_GetError());
    return ok;
}

bool textures_sums(const char *folder, textures_sum_t each, void *data)
{
    char path[700];
    archive_t archive;
    SDL_snprintf(path, sizeof path, "%s/data.csa", folder);
    if (!archive_open(&archive, path))
        return false;
    for (int i = 0; i < archive.count; i++) {
        char name[96];
        texture_file_t file;
        size_t size;
        if (!take_name(archive_name(&archive, i), name, sizeof name))
            continue;
        void *bytes = archive_read(&archive, i, &size);
        if (bytes && texture_file_find(bytes, size, &file) && SDL_max(file.width, file.height) >= TEXTURE_LEAST)
            each(data, name, ~SDL_crc32(0, file.data, texture_level_size(file.width, file.height, file.format, 0)));
        SDL_free(bytes);
    }
    archive_close(&archive);
    return true;
}

static bool count_one(void *data, const game_texture_t *texture)
{
    (void)data;
    (void)texture;
    SDL_AddAtomicInt(&to_save, 1);
    return !SDL_GetAtomicInt(&stopped);
}

static bool save_one(void *data, const game_texture_t *texture)
{
    char path[900];
    (void)data;
    SDL_snprintf(path, sizeof path, "%s/" TEXTURES_FOLDER "/%s.png", save_folder, texture->name);
    SDL_Surface *picture = SDL_CreateSurfaceFrom((int)texture->width, (int)texture->height, SDL_PIXELFORMAT_ABGR8888, (void *)texture->pixels, (int)texture->width * 4);
    if (picture && !SDL_GetPathInfo(path, NULL) && !SDL_SavePNG(picture, path))
        log_line("cannot write %s: %s", path, SDL_GetError());
    SDL_DestroySurface(picture);
    SDL_AddAtomicInt(&saved, 1);
    return !SDL_GetAtomicInt(&stopped);
}

static int SDLCALL save_all(void *unused)
{
    char path[700];
    (void)unused;
    SDL_snprintf(path, sizeof path, "%s/" TEXTURES_FOLDER, save_folder);
    SDL_CreateDirectory(path);
    textures_each(save_folder, false, count_one, NULL);
    textures_each(save_folder, false, save_one, NULL);
    log_line("textures: %d saved as pictures", SDL_GetAtomicInt(&saved));
    SDL_SetAtomicInt(&to_save, 0);
    return 0;
}

bool textures_save_all(const char *folder)
{
    if (SDL_GetAtomicInt(&to_save))
        return false;
    SDL_WaitThread(saver, NULL);
    SDL_strlcpy(save_folder, folder, sizeof save_folder);
    SDL_SetAtomicInt(&stopped, 0);
    SDL_SetAtomicInt(&saved, 0);
    SDL_SetAtomicInt(&to_save, 1);
    saver = SDL_CreateThread(save_all, "textures", NULL);
    return saver != NULL;
}

void textures_stop_saving(void)
{
    SDL_SetAtomicInt(&stopped, 1);
    SDL_WaitThread(saver, NULL);
    saver = NULL;
}

int textures_saved(int *whole)
{
    *whole = SDL_GetAtomicInt(&to_save);
    return SDL_GetAtomicInt(&saved);
}
