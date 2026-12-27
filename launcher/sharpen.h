#ifndef SR_LAUNCHER_SHARPEN_H
#define SR_LAUNCHER_SHARPEN_H

#include <SDL3/SDL.h>
#include <stdbool.h>

#define SHARPEN_TIMES 4

bool sharpen_start(const void *network, size_t size);
SDL_Surface *sharpen(const SDL_Surface *picture, SDL_AtomicInt *stop);

#endif
