#include "downloads.h"

#include <stdlib.h>
#include <string.h>

#include "hash.h"
#include "log.h"
#include "platform.h"


static bool has_hash(const char *path, const char *wanted)
{
    uint8_t digest[32];
    char text[65];
    if (!hash_file(path, digest))
        return false;
    for (int i = 0; i < 32; i++)
        SDL_snprintf(text + i * 2, 3, "%02x", digest[i]);
    return !SDL_strcasecmp(text, wanted);
}

bool download_is_right(const download_t *what, const char *path)
{
    return !what->sha256 || has_hash(path, what->sha256);
}

bool download_is_there(const download_t *what, const char *path)
{
    SDL_PathInfo info;
    return SDL_GetPathInfo(path, &info) && info.size == (Uint64)what->size;
}

bool download(const download_t *what, const char *path, transfer_t *transfer)
{
    char part[1100];
    SDL_snprintf(part, sizeof part, "%s.part", path);
    bool ok = platform_fetch(what->url, part, transfer);
    if (ok && !download_is_right(what, part)) {
        log_line("download: %s is not the file we know", what->url);
        ok = false;
    }
    if (ok) {
        SDL_RemovePath(path);
        ok = SDL_RenamePath(part, path);
    }
    if (!ok)
        SDL_RemovePath(part);
    return ok;
}

bool download_write(const char *path, const void *bytes, size_t size)
{
    char folder[1100];
    SDL_strlcpy(folder, path, sizeof folder);
    char *end = strrchr(folder, '/');
    if (end)
        *end = 0;
    if (SDL_CreateDirectory(folder) && SDL_SaveFile(path, bytes, size))
        return true;
    log_line("download: cannot write %s: %s", path, SDL_GetError());
    return false;
}

static bool unpack_as(const char *path, bool texmod, char *note, size_t size, unpack_t each, void *data)
{
    static SDL_SpinLock turn;
    while (!SDL_TryLockSpinlock(&turn))
        SDL_Delay(20);
    bool ok = texmod ? package_open_texmod(path, note, size) : package_open(path);
    for (int i = 0; ok && i < package_count(); i++) {
        entry_t entry = package_entry(i);
        size_t length = strlen(entry.name);
        if (!length || entry.name[length - 1] == '/')
            continue;
        void *bytes = package_read(i);
        ok = bytes && each(data, &entry, bytes);
        SDL_free(bytes);
    }
    package_close();
    SDL_UnlockSpinlock(&turn);
    return ok;
}

bool download_unpack(const char *path, unpack_t each, void *data)
{
    return unpack_as(path, false, NULL, 0, each, data);
}

bool download_unpack_texmod(const char *path, char *note, size_t size, unpack_t each, void *data)
{
    return unpack_as(path, true, note, size, each, data);
}
