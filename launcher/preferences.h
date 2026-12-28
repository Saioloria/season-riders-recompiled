#ifndef SR_LAUNCHER_PREFERENCES_H
#define SR_LAUNCHER_PREFERENCES_H

#include <stdbool.h>

#define WINDOW_SIZES 9

typedef enum { DISPLAY_BORDERLESS, DISPLAY_WINDOW, DISPLAY_FULLSCREEN, DISPLAYS } display_t;

typedef struct {
    int size, game, display, updates;
    bool original, hurry, plain_pictures;
} preferences_t;

extern preferences_t preferences;
extern const int window_sizes[WINDOW_SIZES][2];

void preferences_load(void);
bool preferences_size_fits(int size);
void preferences_window_size(int *width, int *height);
void preferences_save(void);

#endif
