#ifndef SR_LAUNCHER_EVENTS_H
#define SR_LAUNCHER_EVENTS_H

#include <SDL3/SDL.h>
#include <stdbool.h>

typedef struct {
    bool quit, window, dropped;
} asked_t;

#define DROPPED_FILES 32

bool events_drop_hovers(void);
int events_dropped(const char *files[DROPPED_FILES]);
void events_take(SDL_Window *window, SDL_FRect area, asked_t *asked);

#endif
