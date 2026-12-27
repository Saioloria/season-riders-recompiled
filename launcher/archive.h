#ifndef SR_LAUNCHER_ARCHIVE_H
#define SR_LAUNCHER_ARCHIVE_H

#include <SDL3/SDL.h>
#include <stdbool.h>

typedef struct {
    SDL_IOStream *file;
    char *table;
    int count;
    Sint64 size;
} archive_t;

bool archive_open(archive_t *archive, const char *path);
void archive_close(archive_t *archive);
const char *archive_name(const archive_t *archive, int number);
int archive_find(const archive_t *archive, const char *name);
void *archive_read(const archive_t *archive, int number, size_t *size);
SDL_Surface *archive_picture(const archive_t *archive, int number);

#endif
