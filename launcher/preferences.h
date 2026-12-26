#ifndef SR_LAUNCHER_PREFERENCES_H
#define SR_LAUNCHER_PREFERENCES_H

#include <stdbool.h>

#define WINDOW_SIZES 4

typedef struct {
    int size, game;
    bool original, lamp, fullscreen;
} preferences_t;

extern preferences_t preferences;
extern const int window_sizes[WINDOW_SIZES][2];

void preferences_load(void);
void preferences_save(void);

#endif
