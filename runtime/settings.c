#include "settings.h"

#include <SDL3/SDL.h>
#include <string.h>

#define USUAL_SPEED 5
#define SPEED_STEP 0.09f

#define MODERN_LIGHT {[SCENE_SHADOWS] = 5, [SCENE_TRACED] = 4, [SCENE_LIGHT] = 10, [SCENE_GLOW] = 3, [SCENE_LAMPS] = 5, [SCENE_MOOD] = 3, [SCENE_GRASS] = 4, [SCENE_DETAIL] = 5, [SCENE_TREES] = 5, [SCENE_WATER] = 5, [SCENE_SEASON] = 4}
#define USUAL {.fullscreen = true, .dock_at_edge = true, .white_buttons = true, .autosave = true, .skip_logos = true, .discord = true, .edges = EDGES_AUTOMATIC, .camera_speed = USUAL_SPEED, .mouse_speed = USUAL_SPEED, .swipe_speed = USUAL_SPEED, .music = SETTING_STEPS, .effects = SETTING_STEPS, .scene = MODERN_LIGHT}

settings_t settings = USUAL;
static const settings_t usual = USUAL;

const char *const settings_looks[LOOKS] = {"automatic", "xbox", "playstation", "switch"};
const char *const settings_languages[SETTING_LANGUAGES] = {"installed", "en", "de", "sv", "no", "fi", "cs", "hu"};

const char *const settings_rates[SETTING_RATES] = {"monitor", "30", "60", "90", "120", "144", "240", "unlimited"};
const char *const settings_qualities[SETTING_QUALITIES] = {"automatic", "low", "medium", "high", "highest"};
const char *const settings_resolutions[SETTING_RESOLUTIONS] = {"automatic", "50", "75", "100", "125", "150", "200"};
const char *const settings_sharpnesses[SETTING_SHARPNESSES] = {"automatic", "off", "4x", "16x"};
const char *const settings_returns[SETTING_RETURNS] = {"soon", "later", "never"};
const char *const settings_graphics[SETTING_GRAPHICS] = {"automatic", "directx9", "directx12", "vulkan"};
const char *const settings_huds[SETTING_HUDS] = {"off", "fps", "details"};
const char *const settings_edges[SETTING_EDGES] = {"off", "2x", "4x", "8x", "automatic"};

typedef struct {
    const char *name;
    bool *flag;
    int *number;
    const char *on, *off;
    const char *const *names;
    int count;
} entry_t;

static const entry_t entries[] = {
    {"controls", &settings.classic, NULL, "original", "modern"},
    {"controls_chosen", &settings.controls_chosen, NULL, "yes", "no"},
    {"camera_speed", NULL, &settings.camera_speed, NULL, NULL},
    {"mouse_speed", NULL, &settings.mouse_speed, NULL, NULL},
    {"trackpad_speed", NULL, &settings.swipe_speed, NULL, NULL},
    {"invert_camera", &settings.invert_camera, NULL, "on", "off"},
    {"fullscreen", &settings.fullscreen, NULL, "on", "off"},
    {"window", &settings.old_window, NULL, "original", "free"},
    {"window_maximized", &settings.maximized, NULL, "on", "off"},
    {"menu_bar", &settings.half_fullscreen, NULL, "reachable", "hidden"},
    {"dock_at_edge", &settings.dock_at_edge, NULL, "on", "off"},
    {"button_pictures", &settings.white_buttons, NULL, "white", "coloured"},
    {"buttons", NULL, &settings.look, NULL, NULL, settings_looks, LOOKS},
    {"language", NULL, &settings.language, NULL, NULL, settings_languages, SETTING_LANGUAGES},
    {"autosave", &settings.autosave, NULL, "on", "off"},
    {"logos", &settings.skip_logos, NULL, "skipped", "shown"},
    {"vsync", &settings.vsync, NULL, "on", "off"},
    {"discord", &settings.discord, NULL, "on", "off"},
    {"interface", &settings.modern_bar, NULL, "modern", "original"},
    {"winter_mood", &settings.winter_mood, NULL, "on", "off"},
    {"reshade", &settings.reshade, NULL, "on", "off"},
    {"graphics", NULL, &settings.graphics, NULL, NULL, settings_graphics, SETTING_GRAPHICS},
    {"hud", NULL, &settings.hud, NULL, NULL, settings_huds, SETTING_HUDS},
    {"frame_rate", NULL, &settings.rate, NULL, NULL, settings_rates, SETTING_RATES},
    {"wheel_known", &settings.wheel_known, NULL, "yes", "no"},
    {"quality", NULL, &settings.quality, NULL, NULL, settings_qualities, SETTING_QUALITIES},
    {"quality_found", NULL, &settings.found, NULL, NULL},
    {"quality_lowered", NULL, &settings.lowered, NULL, NULL},
    {"resolution", NULL, &settings.resolution, NULL, NULL, settings_resolutions, SETTING_RESOLUTIONS},
    {"distant_textures", NULL, &settings.sharpness, NULL, NULL, settings_sharpnesses, SETTING_SHARPNESSES},
    {"camera_return", NULL, &settings.camera_return, NULL, NULL, settings_returns, SETTING_RETURNS},
    {"smooth_edges", NULL, &settings.edges, NULL, NULL, settings_edges, SETTING_EDGES},
    {"pixels", &settings.coarse, NULL, "original", "sharp"},
    {"shadows", NULL, &settings.scene[SCENE_SHADOWS], NULL, NULL},
    {"traced_light", NULL, &settings.scene[SCENE_TRACED], NULL, NULL},
    {"smooth_light", NULL, &settings.scene[SCENE_LIGHT], NULL, NULL},
    {"glow", NULL, &settings.scene[SCENE_GLOW], NULL, NULL},
    {"lamps", NULL, &settings.scene[SCENE_LAMPS], NULL, NULL},
    {"season_mood", NULL, &settings.scene[SCENE_MOOD], NULL, NULL},
    {"grass", NULL, &settings.scene[SCENE_GRASS], NULL, NULL},
    {"surfaces", NULL, &settings.scene[SCENE_DETAIL], NULL, NULL},
    {"trees", NULL, &settings.scene[SCENE_TREES], NULL, NULL},
    {"water", NULL, &settings.scene[SCENE_WATER], NULL, NULL},
    {"season_effects", NULL, &settings.scene[SCENE_SEASON], NULL, NULL},
    {"music", NULL, &settings.music, NULL, NULL},
    {"effects", NULL, &settings.effects, NULL, NULL},
};

static const char *const recommended[] = {"controls", "autosave", "logos", "vsync", "interface", "winter_mood", "reshade", "graphics", "hud", "frame_rate", "quality", "resolution", "distant_textures", "camera_return", "smooth_edges", "pixels", "shadows", "traced_light", "smooth_light", "glow", "lamps", "season_mood", "grass", "surfaces", "trees", "water", "season_effects"};

const char *const settings_scene_names[SCENE_LOOKS] = {"shadows", "traced_light", "smooth_light", "glow", "lamps", "season_mood", "grass", "surfaces", "trees", "water", "season_effects"};

static const int presets[PRESETS][SCENE_LOOKS] = {
    [PRESET_MODERN_LIGHT] = MODERN_LIGHT,
    [PRESET_MODERN_MEDIUM] = {[SCENE_SHADOWS] = 7, [SCENE_TRACED] = 6, [SCENE_LIGHT] = 10, [SCENE_GLOW] = 5, [SCENE_LAMPS] = 8, [SCENE_MOOD] = 5, [SCENE_GRASS] = 7, [SCENE_DETAIL] = 7, [SCENE_TREES] = 7, [SCENE_WATER] = 7, [SCENE_SEASON] = 7},
    [PRESET_MODERN] = {[SCENE_SHADOWS] = 9, [SCENE_TRACED] = 8, [SCENE_LIGHT] = 10, [SCENE_GLOW] = 7, [SCENE_LAMPS] = 10, [SCENE_MOOD] = 8, [SCENE_GRASS] = 9, [SCENE_DETAIL] = 9, [SCENE_TREES] = 9, [SCENE_WATER] = 9, [SCENE_SEASON] = 9},
};

preset_t settings_preset(void)
{
    preset_t found = settings.coarse ? PRESET_ORIGINAL : PRESET_ORIGINAL_PLUS;
    while (found < PRESETS && memcmp(settings.scene, presets[found], sizeof settings.scene))
        found++;
    return settings.coarse && found > PRESET_ORIGINAL ? PRESETS : found;
}

void settings_use_preset(preset_t preset)
{
    memcpy(settings.scene, presets[preset], sizeof settings.scene);
    settings.coarse = preset == PRESET_ORIGINAL;
}

void settings_next_preset(int step)
{
    preset_t now = settings_preset();
    int next = now == PRESETS ? (step > 0 ? 0 : PRESETS - 1) : ((int)now + step + PRESETS) % PRESETS;
    settings_use_preset((preset_t)next);
}

static bool has_looks(void)
{
    return memcmp(settings.scene, presets[PRESET_ORIGINAL], sizeof settings.scene) != 0;
}

edition_t settings_edition(void)
{
    return settings.coarse ? EDITION_ORIGINAL : has_looks() ? EDITION_REMASTERED_PLUS : EDITION_REMASTERED;
}

const int *settings_looks_of_plus(void)
{
    return has_looks() ? settings.scene : presets[PRESET_MODERN_LIGHT];
}

window_mode_t settings_window(void)
{
    return settings.fullscreen ? WINDOW_FULL : settings.old_window ? WINDOW_OLD : WINDOW_FREE;
}

void settings_use_window(window_mode_t mode)
{
    settings.fullscreen = mode == WINDOW_FULL;
    if (mode != WINDOW_FULL)
        settings.old_window = mode == WINDOW_OLD;
}

static bool is_recommended(const entry_t *entry)
{
    for (size_t i = 0; i < SDL_arraysize(recommended); i++)
        if (!strcmp(entry->name, recommended[i]))
            return true;
    return false;
}

static const void *usual_of(const void *value)
{
    return (const char *)&usual + ((const char *)value - (const char *)&settings);
}

bool settings_are_usual(void)
{
    for (size_t i = 0; i < SDL_arraysize(entries); i++) {
        const entry_t *entry = &entries[i];
        if (is_recommended(entry) && (entry->flag ? *entry->flag != *(const bool *)usual_of(entry->flag) : *entry->number != *(const int *)usual_of(entry->number)))
            return false;
    }
    return !settings.pack[0];
}

void settings_make_usual(void)
{
    for (size_t i = 0; i < SDL_arraysize(entries); i++) {
        const entry_t *entry = &entries[i];
        if (is_recommended(entry) && entry->flag)
            *entry->flag = *(const bool *)usual_of(entry->flag);
        else if (is_recommended(entry))
            *entry->number = *(const int *)usual_of(entry->number);
    }
    settings.lowered = 0;
    settings.pack[0] = 0;
}

static int find_name(const entry_t *entry, const char *value)
{
    for (int i = 0; i < entry->count; i++)
        if (!strcmp(entry->names[i], value))
            return i;
    return 0;
}

bool settings_read(const char *name, const char *value)
{
    if (!strcmp(name, "texture_pack")) {
        SDL_strlcpy(settings.pack, strcmp(value, "original") ? value : "", sizeof settings.pack);
        return true;
    }
    if (!strcmp(name, "show_frame_rate")) {
        settings.hud = strcmp(value, "on") ? HUD_OFF : HUD_FPS;
        return true;
    }
    for (size_t i = 0; i < SDL_arraysize(entries); i++) {
        const entry_t *entry = &entries[i];
        if (strcmp(entry->name, name))
            continue;
        if (entry->flag)
            *entry->flag = !strcmp(value, entry->on);
        else if (entry->names)
            *entry->number = find_name(entry, value);
        else
            *entry->number = SDL_clamp(SDL_atoi(value), 0, SETTING_STEPS);
        return true;
    }
    return false;
}

void settings_write(void (*line)(void *file, const char *name, const char *value), void *file)
{
    line(file, "texture_pack", settings.pack[0] ? settings.pack : "original");
    for (size_t i = 0; i < SDL_arraysize(entries); i++) {
        const entry_t *entry = &entries[i];
        char number[16];
        if (entry->number)
            SDL_snprintf(number, sizeof number, "%d", *entry->number);
        if (entry->names)
            SDL_strlcpy(number, entry->names[*entry->number], sizeof number);
        line(file, entry->name, entry->flag ? (*entry->flag ? entry->on : entry->off) : number);
    }
}

static float speed_factor(int speed)
{
    return (float)SDL_max(speed, 1) * SPEED_STEP;
}

float settings_camera_factor(void)
{
    return speed_factor(settings.camera_speed);
}

float settings_mouse_factor(void)
{
    return speed_factor(settings.mouse_speed);
}

float settings_swipe_factor(void)
{
    return speed_factor(settings.swipe_speed);
}
