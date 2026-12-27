#ifndef SR_LAUNCHER_ARTWORK_H
#define SR_LAUNCHER_ARTWORK_H

#include "games.h"
#include "gl.h"

#define ARTWORK_NETWORK "realesr-animevideov3-x4.ncnn"
#define MEDALS 12

typedef struct {
    texture_t picture, medal, medals[MEDALS];
    int medal_count;
    SDL_FPoint tip;
    bool shown;
} artwork_t;

extern artwork_t artworks[GAMES];
extern texture_t artwork_map;

bool artwork_start(void);
void artwork_update(void);
void artwork_hold(int game);
void artwork_release(void);
void artwork_stop(void);

#endif
