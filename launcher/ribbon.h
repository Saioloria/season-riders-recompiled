#ifndef SR_LAUNCHER_RIBBON_H
#define SR_LAUNCHER_RIBBON_H

#include <SDL3/SDL.h>
#include <stdbool.h>

bool ribbon_start(void);
void ribbon_drop(void);
void ribbon_update(float seconds, bool calm);
void ribbon_draw(int game, float place, SDL_FColor color);

#endif
