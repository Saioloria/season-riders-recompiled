#ifndef SR_SETTINGS_H
#define SR_SETTINGS_H

#include <stdbool.h>

#define SETTING_STEPS 10

typedef struct {
    bool classic, controls_chosen, invert_camera, swap_sticks, fullscreen, white_buttons;
    int camera_speed, music, effects;
} settings_t;

extern settings_t settings;

bool settings_read(const char *name, const char *value);
void settings_write(void (*line)(void *file, const char *name, const char *value), void *file);
float settings_camera_factor(void);

#endif
