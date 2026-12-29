#ifndef SR_DOCK_H
#define SR_DOCK_H

#include <SDL3/SDL.h>
#include <stdbool.h>

#ifdef __APPLE__
#define HAS_DOCK true
#else
#define HAS_DOCK false
#endif

typedef struct {
    bool open;
    Uint64 reached, left;
} dock_t;

bool dock_step(dock_t *dock, Uint64 now, float distance, bool half, bool reacts);
bool dock_update(SDL_Window *window, bool fullscreen, bool usable);

#endif
