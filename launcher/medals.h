#ifndef SR_LAUNCHER_MEDALS_H
#define SR_LAUNCHER_MEDALS_H

#include <SDL3/SDL.h>
#include <stdbool.h>

SDL_Surface *medals_clean(const SDL_Surface *original, bool pale_rim, bool large, SDL_AtomicInt *stop);
SDL_FPoint medals_tip(const SDL_Surface *medal);

#endif
