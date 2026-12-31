#ifndef SR_LAUNCHER_TRIAL_H
#define SR_LAUNCHER_TRIAL_H

#include <SDL3/SDL.h>
#include <stdbool.h>

#include "settings.h"

#define TRIAL_STEPS 32

typedef enum { TRIAL_NOTHING, TRIAL_RUNS, TRIAL_DONE, TRIAL_FAILED } trial_state_t;

typedef struct {
    play_way_t way;
    char resolution[8], edges[8];
    int frames;
    bool done;
} trial_step_t;

typedef struct {
    bool known, enough;
    int step, rate, reach;
    char view[1024], ride[1024];
    int pictures, pictures_a_second;
} way_result_t;

typedef struct {
    trial_state_t state;
    int game, width, height, film_count, step_count, current, rides;
    char film[1024];
    trial_step_t steps[TRIAL_STEPS];
    way_result_t ways[WAYS];
} trial_t;

extern trial_t trial;

bool trial_start(int game, int width, int height);
bool trial_load(void);
bool trial_is_kept(void);
void trial_update(void);
void trial_stop(void);
play_way_t trial_recommended(void);
void trial_use(play_way_t way);

#endif
