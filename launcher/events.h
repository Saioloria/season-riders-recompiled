#ifndef SR_LAUNCHER_EVENTS_H
#define SR_LAUNCHER_EVENTS_H

#include <SDL3/SDL.h>
#include <stdbool.h>

typedef struct {
    bool quit, window;
} asked_t;

void events_take(SDL_Window *window, SDL_FRect area, asked_t *asked);

#endif
