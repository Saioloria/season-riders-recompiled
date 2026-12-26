#ifndef SR_LAUNCHER_PICTURES_H
#define SR_LAUNCHER_PICTURES_H

#include "gl.h"

typedef struct {
    const char *file;
    texture_t *texture;
    bool mipmaps;
    SDL_Surface *surface;
} picture_t;

bool pictures_load(picture_t *pictures, int count);
SDL_Surface *pictures_decode(const char *file);
void pictures_free(SDL_Surface *surface);
void *pictures_read(const char *file, size_t *size);

#endif
