#ifndef SR_LAUNCHER_PICTURES_H
#define SR_LAUNCHER_PICTURES_H

#include "gl.h"

typedef struct {
    const char *file;
    texture_t *texture;
    bool solid;
    SDL_Surface *surface;
} picture_t;

bool pictures_load(picture_t *pictures, int count);
SDL_Surface *pictures_decode(const char *file);
SDL_Surface *pictures_decode_from(const char *file, const void *data, size_t size);
void pictures_free(SDL_Surface *surface);
typedef void *(*pictures_source_t)(const char *file, size_t *size);

void pictures_from(pictures_source_t source);
void *pictures_read(const char *file, size_t *size);

#endif
