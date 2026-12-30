#ifndef SR_SETTINGS_H
#define SR_SETTINGS_H

#include <stdbool.h>

#define SETTING_STEPS 10

typedef enum { SCENE_SHADOWS, SCENE_TRACED, SCENE_LIGHT, SCENE_GLOW, SCENE_LAMPS, SCENE_MOOD, SCENE_GRASS, SCENE_DETAIL, SCENE_TREES, SCENE_WATER, SCENE_SEASON, SCENE_LOOKS } scene_look_t;
typedef enum { PRESET_ORIGINAL, PRESET_ORIGINAL_PLUS, PRESET_MODERN_LIGHT, PRESET_MODERN_MEDIUM, PRESET_MODERN, PRESETS } preset_t;
typedef enum { WINDOW_FULL, WINDOW_FREE, WINDOW_OLD, WINDOW_MODES } window_mode_t;
typedef enum { EDITION_ORIGINAL, EDITION_REMASTERED, EDITION_REMASTERED_PLUS, EDITIONS } edition_t;

typedef struct {
    bool classic, controls_chosen, invert_camera, swap_sticks, fullscreen, white_buttons, autosave, wheel_known, skip_logos, vsync, reshade, discord, modern_bar, winter_mood, half_fullscreen, dock_at_edge, coarse, old_window, maximized;
    int camera_speed, mouse_speed, swipe_speed, camera_return, hud, graphics, music, effects, look, language, edges, rate, quality, resolution, sharpness, lowered, found;
    int scene[SCENE_LOOKS];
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

extern const char *const settings_scene_names[SCENE_LOOKS];
preset_t settings_preset(void);
void settings_use_preset(preset_t preset);
void settings_next_preset(int step);
edition_t settings_edition(void);
window_mode_t settings_window(void);
void settings_use_window(window_mode_t mode);
const int *settings_looks_of_plus(void);
bool settings_are_usual(void);
void settings_make_usual(void);
bool settings_read(const char *name, const char *value);
void settings_write(void (*line)(void *file, const char *name, const char *value), void *file);
float settings_camera_factor(void);
float settings_mouse_factor(void);
float settings_swipe_factor(void);

#endif
