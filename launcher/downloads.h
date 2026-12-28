#ifndef SR_LAUNCHER_DOWNLOADS_H
#define SR_LAUNCHER_DOWNLOADS_H

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stddef.h>

#include "package.h"
#include "platform.h"

typedef struct {
    const char *url, *sha256;
    int size;
} download_t;

typedef bool (*unpack_t)(void *data, const entry_t *entry, const void *bytes);

bool download(const download_t *what, const char *path, transfer_t *transfer);
bool download_is_right(const download_t *what, const char *path);
bool download_is_there(const download_t *what, const char *path);
bool download_unpack(const char *path, unpack_t each, void *data);
bool download_unpack_texmod(const char *path, char *note, size_t size, unpack_t each, void *data);
bool download_write(const char *path, const void *bytes, size_t size);

#endif
