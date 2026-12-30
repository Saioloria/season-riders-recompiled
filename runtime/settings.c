#include "settings.h"

#include <SDL3/SDL.h>
#include <string.h>

#define USUAL_SPEED 5
#define SPEED_STEP 0.09f

#define ALL_LIGHT {[SCENE_SHADOWS] = STRENGTH_LIGHT, [SCENE_TRACED] = STRENGTH_LIGHT, [SCENE_LIGHT] = STRENGTH_LIGHT, [SCENE_GLOW] = STRENGTH_LIGHT, [SCENE_LAMPS] = STRENGTH_LIGHT, [SCENE_MOOD] = STRENGTH_LIGHT, [SCENE_GRASS] = STRENGTH_LIGHT, [SCENE_DETAIL] = STRENGTH_LIGHT, [SCENE_TREES] = STRENGTH_LIGHT, [SCENE_WATER] = STRENGTH_LIGHT, [SCENE_SEASON] = STRENGTH_LIGHT}
#define USUAL {.fullscreen = true, .dock_at_edge = true, .white_buttons = true, .autosave = true, .skip_logos = true, .discord = true, .edges = EDGES_AUTOMATIC, .camera_speed = USUAL_SPEED, .mouse_speed = USUAL_SPEED, .swipe_speed = USUAL_SPEED, .music = SETTING_STEPS, .effects = SETTING_STEPS, .scene = ALL_LIGHT}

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

static const char *const strength_names[STRENGTHS] = {"off", "light", "medium", "high", "ultra"};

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
    {"shape", &settings.old_shape, NULL, "original", "screen"},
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
    {"looks", &settings.looks_off, NULL, "off", "on"},
    {"unfinished_effects", &settings.unfinished, NULL, "on", "off"},
    {"shadows", NULL, &settings.scene[SCENE_SHADOWS], NULL, NULL, strength_names, STRENGTHS},
    {"traced_light", NULL, &settings.scene[SCENE_TRACED], NULL, NULL, strength_names, STRENGTHS},
    {"smooth_light", NULL, &settings.scene[SCENE_LIGHT], NULL, NULL, strength_names, STRENGTHS},
    {"glow", NULL, &settings.scene[SCENE_GLOW], NULL, NULL, strength_names, STRENGTHS},
    {"lamps", NULL, &settings.scene[SCENE_LAMPS], NULL, NULL, strength_names, STRENGTHS},
    {"season_mood", NULL, &settings.scene[SCENE_MOOD], NULL, NULL, strength_names, STRENGTHS},
    {"grass", NULL, &settings.scene[SCENE_GRASS], NULL, NULL, strength_names, STRENGTHS},
    {"surfaces", NULL, &settings.scene[SCENE_DETAIL], NULL, NULL, strength_names, STRENGTHS},
    {"trees", NULL, &settings.scene[SCENE_TREES], NULL, NULL, strength_names, STRENGTHS},
    {"water", NULL, &settings.scene[SCENE_WATER], NULL, NULL, strength_names, STRENGTHS},
    {"season_effects", NULL, &settings.scene[SCENE_SEASON], NULL, NULL, strength_names, STRENGTHS},
    {"music", NULL, &settings.music, NULL, NULL},
    {"effects", NULL, &settings.effects, NULL, NULL},
};

static const char *const recommended[] = {"controls", "autosave", "logos", "vsync", "interface", "winter_mood", "reshade", "graphics", "hud", "frame_rate", "quality", "resolution", "distant_textures", "camera_return", "smooth_edges", "pixels", "looks", "shape", "shadows", "traced_light", "smooth_light", "glow", "lamps", "season_mood", "grass", "surfaces", "trees", "water", "season_effects"};

const char *const settings_scene_names[SCENE_LOOKS] = {"shadows", "traced_light", "smooth_light", "glow", "lamps", "season_mood", "grass", "surfaces", "trees", "water", "season_effects"};

static const int amounts_of[STRENGTHS][SCENE_LOOKS] = {
    [STRENGTH_LIGHT] = {[SCENE_SHADOWS] = 5, [SCENE_TRACED] = 4, [SCENE_LIGHT] = 10, [SCENE_GLOW] = 3, [SCENE_LAMPS] = 5, [SCENE_MOOD] = 3, [SCENE_GRASS] = 4, [SCENE_DETAIL] = 5, [SCENE_TREES] = 5, [SCENE_WATER] = 5, [SCENE_SEASON] = 4},
    [STRENGTH_MEDIUM] = {[SCENE_SHADOWS] = 7, [SCENE_TRACED] = 6, [SCENE_LIGHT] = 10, [SCENE_GLOW] = 5, [SCENE_LAMPS] = 8, [SCENE_MOOD] = 5, [SCENE_GRASS] = 7, [SCENE_DETAIL] = 7, [SCENE_TREES] = 7, [SCENE_WATER] = 7, [SCENE_SEASON] = 7},
    [STRENGTH_HIGH] = {[SCENE_SHADOWS] = 9, [SCENE_TRACED] = 8, [SCENE_LIGHT] = 10, [SCENE_GLOW] = 7, [SCENE_LAMPS] = 10, [SCENE_MOOD] = 8, [SCENE_GRASS] = 9, [SCENE_DETAIL] = 9, [SCENE_TREES] = 9, [SCENE_WATER] = 9, [SCENE_SEASON] = 9},
    [STRENGTH_ULTRA] = {[SCENE_SHADOWS] = SETTING_STEPS, [SCENE_TRACED] = SETTING_STEPS, [SCENE_LIGHT] = SETTING_STEPS, [SCENE_GLOW] = SETTING_STEPS, [SCENE_LAMPS] = SETTING_STEPS, [SCENE_MOOD] = SETTING_STEPS, [SCENE_GRASS] = SETTING_STEPS, [SCENE_DETAIL] = SETTING_STEPS, [SCENE_TREES] = SETTING_STEPS, [SCENE_WATER] = SETTING_STEPS, [SCENE_SEASON] = SETTING_STEPS},
};
static const int all_light[SCENE_LOOKS] = ALL_LIGHT;

bool settings_look_is_switch(scene_look_t look)
{
    return look == SCENE_LIGHT;
}

static int level_of(int look, strength_t strength)
{
    return settings_look_is_switch((scene_look_t)look) ? SDL_min((int)strength, STRENGTH_LIGHT) : (int)strength;
}

void settings_amounts(const int *levels, int *amounts)
{
    for (int i = 0; i < SCENE_LOOKS; i++)
        amounts[i] = amounts_of[SDL_clamp(levels[i], 0, STRENGTHS - 1)][i];
}

static int nearest_level(int look, int amount)
{
    int best = STRENGTH_OFF;
    for (int i = STRENGTH_LIGHT; amount > 0 && i < STRENGTHS; i++)
        if (best == STRENGTH_OFF || SDL_abs(amounts_of[i][look] - amount) < SDL_abs(amounts_of[best][look] - amount))
            best = i;
    return level_of(look, (strength_t)best);
}

static bool has_amounts(void)
{
    for (int i = 0; i < SCENE_LOOKS; i++)
        if (settings.scene[i])
            return true;
    return false;
}

edition_t settings_edition(void)
{
    return settings.coarse ? EDITION_ORIGINAL : settings.unfinished && !settings.looks_off && has_amounts() ? EDITION_REMASTERED_PLUS : EDITION_REMASTERED;
}

const int *settings_looks_of_plus(void)
{
    return has_amounts() ? settings.scene : all_light;
}

style_t settings_style(void)
{
    edition_t edition = settings_edition();
    if (edition == EDITION_ORIGINAL)
        return STYLE_ORIGINAL;
    if (edition == EDITION_REMASTERED_PLUS)
        return STYLE_REMASTERED_PLUS;
    return settings.pack[0] ? STYLE_REMASTERED : STYLE_ORIGINAL_PLUS;
}

static char last_pack[sizeof settings.pack];

void settings_use_style(style_t style, const char *pack)
{
    if (settings.pack[0])
        SDL_strlcpy(last_pack, settings.pack, sizeof last_pack);
    settings.coarse = style == STYLE_ORIGINAL;
    settings.looks_off = style != STYLE_REMASTERED_PLUS;
    if (style == STYLE_REMASTERED_PLUS && !has_amounts())
        settings_use_strength(STRENGTH_LIGHT);
    if (style == STYLE_ORIGINAL_PLUS)
        settings.pack[0] = 0;
    else if (style != STYLE_ORIGINAL && !settings.pack[0])
        SDL_strlcpy(settings.pack, last_pack[0] ? last_pack : pack, sizeof settings.pack);
}

void settings_next_style(int step, const char *pack, bool with_looks)
{
    style_t style = settings_style();
    do
        style = (style_t)(((int)style + step + STYLES) % STYLES);
    while ((style == STYLE_REMASTERED && !pack[0]) || (style == STYLE_REMASTERED_PLUS && !with_looks));
    settings_use_style(style, pack);
}

strength_t settings_strength(void)
{
    for (int found = STRENGTH_LIGHT; found < STRENGTHS; found++) {
        int same = 0;
        while (same < SCENE_LOOKS && settings.scene[same] == level_of(same, (strength_t)found))
            same++;
        if (same == SCENE_LOOKS)
            return (strength_t)found;
    }
    return STRENGTHS;
}

void settings_use_strength(strength_t strength)
{
    for (int i = 0; i < SCENE_LOOKS; i++)
        settings.scene[i] = level_of(i, strength);
}

void settings_next_strength(int step)
{
    strength_t now = settings_strength();
    int count = STRENGTHS - STRENGTH_LIGHT, at = now == STRENGTHS ? (step > 0 ? 0 : count - 1) : ((int)now - STRENGTH_LIGHT + step + count) % count;
    settings_use_strength((strength_t)(STRENGTH_LIGHT + at));
}

void settings_next_look(scene_look_t look, int step)
{
    int count = level_of(look, STRENGTH_ULTRA) + 1;
    settings.scene[look] = (settings.scene[look] + step + count) % count;
}

void settings_shape(int *width, int *height)
{
    if (settings.old_shape && *width * 3 > *height * 4)
        *width = (*height * 4 + 1) / 3;
    else if (settings.old_shape)
        *height = (*width * 3 + 2) / 4;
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

static bool is_usual(const entry_t *entry)
{
    return entry->flag ? *entry->flag == *(const bool *)usual_of(entry->flag) : *entry->number == *(const int *)usual_of(entry->number);
}

static void make_usual(const entry_t *entry)
{
    if (entry->flag)
        *entry->flag = *(const bool *)usual_of(entry->flag);
    else
        *entry->number = *(const int *)usual_of(entry->number);
}

bool settings_are_usual(void)
{
    for (size_t i = 0; i < SDL_arraysize(entries); i++)
        if (is_recommended(&entries[i]) && !is_usual(&entries[i]))
            return false;
    return !settings.pack[0];
}

void settings_make_usual(void)
{
    for (size_t i = 0; i < SDL_arraysize(entries); i++)
        if (is_recommended(&entries[i]))
            make_usual(&entries[i]);
    settings.lowered = 0;
    settings.pack[0] = 0;
}

static const char *const groups[GROUPS][24] = {
    [GROUP_GRAPHICS] = {"pixels", "looks", "shadows", "traced_light", "smooth_light", "glow", "lamps", "season_mood", "grass", "surfaces", "trees", "water", "season_effects", "quality", "resolution", "distant_textures", "smooth_edges", "winter_mood", "reshade", "graphics"},
    [GROUP_DISPLAY] = {"fullscreen", "shape", "menu_bar", "dock_at_edge", "vsync", "hud", "frame_rate"},
    [GROUP_SOUND] = {"music", "effects"},
    [GROUP_CONTROLS] = {"controls", "camera_speed", "mouse_speed", "trackpad_speed", "invert_camera", "button_pictures", "buttons", "camera_return"},
};

static bool is_in_group(const entry_t *entry, group_t group)
{
    for (int i = 0; groups[group][i]; i++)
        if (!strcmp(entry->name, groups[group][i]))
            return true;
    return false;
}

bool settings_group_is_usual(group_t group)
{
    for (size_t i = 0; i < SDL_arraysize(entries); i++)
        if (is_in_group(&entries[i], group) && !is_usual(&entries[i]))
            return false;
    return group == GROUP_GRAPHICS ? !settings.pack[0] : group == GROUP_CONTROLS ? !settings.swap_sticks : true;
}

void settings_reset_group(group_t group)
{
    for (size_t i = 0; i < SDL_arraysize(entries); i++)
        if (is_in_group(&entries[i], group))
            make_usual(&entries[i]);
    if (group == GROUP_GRAPHICS) {
        settings.lowered = 0;
        settings.pack[0] = 0;
    }
    if (group == GROUP_CONTROLS)
        settings.swap_sticks = false;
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
        else if (entry->names == strength_names && SDL_isdigit(*value))
            *entry->number = nearest_level((int)(entry->number - settings.scene), SDL_atoi(value));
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
