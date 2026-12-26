#ifndef SR_LAUNCHER_SCENE_H
#define SR_LAUNCHER_SCENE_H

#include <SDL3/SDL.h>
#include <stdbool.h>

#include "places.h"

typedef struct {
    int chosen;
    float ready[4];
    bool lamp, open, away, calm;
    int hot;
} scene_wish_t;

bool scene_start(void);
int scene_place_at(float x, float y);
void scene_update(const scene_wish_t *wish, float seconds);
void scene_leave(void);
void scene_come_back(void);
float scene_left(void);
void scene_skip(float seconds);
bool scene_draw(int width, int height, SDL_FRect stage);

#endif
