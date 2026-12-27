#ifndef SR_LAUNCHER_ENLARGE_H
#define SR_LAUNCHER_ENLARGE_H

#include <SDL3/SDL.h>
#include <stdbool.h>

#define ENLARGED 4

SDL_Surface *enlarge_prepare(const Uint8 *pixels, int width, int height, bool see_through);
Uint8 *enlarge_finish(const SDL_Surface *large, const Uint8 *pixels, int width, int height, bool see_through, int *new_width, int *new_height);

#endif
