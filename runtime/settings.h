#ifndef SR_SETTINGS_H
#define SR_SETTINGS_H

#include <stdbool.h>

#define SETTING_STEPS 10

typedef struct {
    bool classic, controls_chosen, invert_camera, swap_sticks, fullscreen, white_buttons, autosave, wheel_known, skip_logos, vsync, reshade, discord, modern_bar, winter_mood, half_fullscreen, dock_at_edge;
    int camera_speed, mouse_speed, swipe_speed, camera_return, hud, graphics, music, effects, look, language, edges, rate, quality, resolution, sharpness, lowered, found;
    char pack[64];
} settings_t;

typedef enum { GRAPHICS_AUTOMATIC, GRAPHICS_DIRECTX9, GRAPHICS_DIRECTX12, GRAPHICS_VULKAN } graphics_t;
typedef enum { HUD_OFF, HUD_FPS, HUD_DETAILS } hud_t;
typedef enum { RETURN_SOON, RETURN_LATER, RETURN_NEVER } camera_return_t;
typedef enum { LOOK_AUTOMATIC, LOOK_XBOX, LOOK_PLAYSTATION, LOOK_SWITCH, LOOKS } look_t;

#define SETTING_LANGUAGES 8

#define SETTING_RATES 8
#define RATE_MONITOR 0
#define RATE_UNLIMITED (SETTING_RATES - 1)

#define SETTING_QUALITIES 5
#define SETTING_RESOLUTIONS 7
#define SETTING_SHARPNESSES 4

#define SETTING_EDGES 5
#define SETTING_RETURNS 3
#define SETTING_HUDS 3
#define SETTING_GRAPHICS 4
#define EDGES_AUTOMATIC 4

extern settings_t settings;
extern const char *const settings_qualities[SETTING_QUALITIES], *const settings_resolutions[SETTING_RESOLUTIONS], *const settings_sharpnesses[SETTING_SHARPNESSES];
extern const char *const settings_returns[SETTING_RETURNS], *const settings_huds[SETTING_HUDS], *const settings_graphics[SETTING_GRAPHICS];
extern const char *const settings_edges[SETTING_EDGES], *const settings_rates[SETTING_RATES];
extern const char *const settings_looks[LOOKS], *const settings_languages[SETTING_LANGUAGES];

bool settings_are_usual(void);
void settings_make_usual(void);
bool settings_read(const char *name, const char *value);
void settings_write(void (*line)(void *file, const char *name, const char *value), void *file);
float settings_camera_factor(void);
float settings_mouse_factor(void);
float settings_swipe_factor(void);

#endif
