#ifndef SR_SETTINGS_H
#define SR_SETTINGS_H

#include <stdbool.h>

#define SETTING_STEPS 10

typedef struct {
    bool classic, controls_chosen, invert_camera, swap_sticks, fullscreen, white_buttons, autosave, sharp, wheel_known;
    int camera_speed, music, effects, look, language, edges;
} settings_t;

typedef enum { LOOK_AUTOMATIC, LOOK_XBOX, LOOK_PLAYSTATION, LOOK_SWITCH, LOOKS } look_t;

#define SETTING_LANGUAGES 8

#define SETTING_EDGES 5
#define EDGES_AUTOMATIC 4

extern settings_t settings;
extern const char *const settings_edges[SETTING_EDGES];
extern const char *const settings_looks[LOOKS], *const settings_languages[SETTING_LANGUAGES];

bool settings_read(const char *name, const char *value);
void settings_write(void (*line)(void *file, const char *name, const char *value), void *file);
float settings_camera_factor(void);

#endif
