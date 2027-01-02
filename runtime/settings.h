#ifndef SR_SETTINGS_H
#define SR_SETTINGS_H

#include <stdbool.h>
#include <stddef.h>

#define SETTING_STEPS 10

typedef enum { SCENE_LIGHT, SCENE_SHADOWS, SCENE_GRASS, SCENE_WIND, SCENE_TRACKS, SCENE_SNOW, SCENE_WATER, SCENE_LAMPS, SCENE_AIR, SCENE_BLOOM, SCENE_RAYS, SCENE_VIGNETTE, SCENE_FOCUS, SCENE_LOOKS } scene_look_t;
typedef enum { FILTER_OFF, FILTER_SEASON, FILTER_NOSTALGIA, FILTERS } filter_t;
typedef enum { FILTER_LIGHT, FILTER_MEDIUM, FILTER_HIGH, FILTER_STRENGTHS } filter_strength_t;
typedef enum { RAIN_OFF, RAIN_LIGHT, RAIN_MEDIUM, RAIN_STRONG, RAINS } rain_t;
typedef enum { GRASS_OFF, GRASS_AS_BEFORE, GRASS_LIGHT, GRASS_MEDIUM, GRASS_HIGH, GRASS_ULTRA, GRASSES } grass_t;
typedef enum { TRACKS_OFF, TRACKS_FADE, TRACKS_STAY, TRACKS } tracks_t;
typedef enum { WAY_ORIGINAL, WAY_NOSTALGIA, WAY_REMASTERED, WAYS } play_way_t;
typedef enum { STYLE_ORIGINAL, STYLE_ORIGINAL_PLUS, STYLE_REMASTERED, STYLE_REMASTERED_PLUS, STYLES } style_t;
typedef enum { STRENGTH_OFF, STRENGTH_LIGHT, STRENGTH_MEDIUM, STRENGTH_HIGH, STRENGTH_ULTRA, STRENGTHS } strength_t;
typedef enum { GROUP_GRAPHICS, GROUP_DISPLAY, GROUP_SOUND, GROUP_CONTROLS, GROUPS } group_t;
typedef enum { EDITION_ORIGINAL, EDITION_REMASTERED, EDITION_REMASTERED_PLUS, EDITIONS } edition_t;

typedef struct {
    bool classic, controls_chosen, invert_camera, swap_sticks, fullscreen, white_buttons, autosave, wheel_known, skip_logos, vsync, reshade, discord, modern_bar, half_fullscreen, dock_at_edge, coarse, old_shape, maximized, hide_bar, looks_off, own_effects, try_effects, show_hints, plain_letters;
    int camera_speed, mouse_speed, swipe_speed, dead_zone, large_text, hints, camera_return, hud, graphics, music, effects, look, language, edges, rate, quality, resolution, sharpness, lowered, found, filter, filter_strength, rain, effects_found, effects_lowered, measured, measured_rows, measured_rate;
    int scene[SCENE_LOOKS];
    char pack[64];
} settings_t;

typedef enum { GRAPHICS_AUTOMATIC, GRAPHICS_DIRECTX9, GRAPHICS_DIRECTX12, GRAPHICS_VULKAN } graphics_t;
typedef enum { HUD_OFF, HUD_FPS, HUD_DETAILS } hud_t;
typedef enum { RETURN_SOON, RETURN_LATER, RETURN_NEVER } camera_return_t;
typedef enum { LOOK_AUTOMATIC, LOOK_XBOX, LOOK_PLAYSTATION, LOOK_SWITCH, LOOK_STEAM, LOOKS } look_t;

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
#define DEAD_ZONES 3
#define LARGE_TEXTS 3
#define LARGE_TEXT_ON 1
#define LARGE_TEXT_OFF 2
#define EDGES_AUTOMATIC 4
#define SETTING_STEPS_OF_PICTURE 9
#define ROWS_TO_ENLARGE 1440

typedef struct {
    int resolution, edges;
} picture_step_t;

extern settings_t settings;
extern const picture_step_t settings_picture_steps[SETTING_STEPS_OF_PICTURE];
extern const char *const settings_qualities[SETTING_QUALITIES], *const settings_resolutions[SETTING_RESOLUTIONS], *const settings_sharpnesses[SETTING_SHARPNESSES];
extern const char *const settings_returns[SETTING_RETURNS], *const settings_huds[SETTING_HUDS], *const settings_graphics[SETTING_GRAPHICS];
extern const char *const settings_edges[SETTING_EDGES], *const settings_rates[SETTING_RATES], *const settings_dead_zones[DEAD_ZONES], *const settings_large_texts[LARGE_TEXTS];
extern const char *const settings_looks[LOOKS], *const settings_languages[SETTING_LANGUAGES];

extern const char *const settings_scene_names[SCENE_LOOKS];
style_t settings_style(void);
void settings_use_style(style_t style, const char *pack);
play_way_t settings_way(void);
void settings_use_way(play_way_t way, const char *pack);
void settings_next_style(int step, const char *pack, bool with_looks);
strength_t settings_strength(void);
void settings_use_strength(strength_t strength);
void settings_next_strength(int step);
const int *settings_preset(strength_t strength);
strength_t settings_suggested(void);
void settings_follow_effects(void);
bool settings_lower_effects(void);
void settings_next_look(scene_look_t look, int step);
int settings_look_levels(scene_look_t look);
bool settings_look_is_built(scene_look_t look);
bool settings_group_is_usual(group_t group);
void settings_reset_group(group_t group);
edition_t settings_edition(void);
void settings_shape(int *width, int *height);
const int *settings_looks_of_plus(void);
bool settings_are_usual(void);
void settings_make_usual(void);
bool settings_read(const char *name, const char *value);
void settings_write(void (*line)(void *file, const char *name, const char *value), void *file);
float settings_camera_factor(void);
float settings_dead_zone(void);
void settings_switch_hints(void);
float settings_text_factor(float lines);
const char *settings_times(char *text, size_t size, float scale, bool comma);
float settings_mouse_factor(void);
float settings_swipe_factor(void);

#endif
