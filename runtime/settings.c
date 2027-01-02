#include "settings.h"

#include <SDL3/SDL.h>
#include <string.h>

#define USUAL_SPEED 5
#define SPEED_STEP 0.09f
#define MOST_MEASURED 16384
#define SMALL_SCREEN 800.5f
#define LARGER_TEXT 1.2f

#define ALL_LIGHT {[SCENE_LIGHT] = STRENGTH_LIGHT, [SCENE_GRASS] = GRASS_AS_BEFORE, [SCENE_WIND] = STRENGTH_LIGHT, [SCENE_TRACKS] = TRACKS_FADE, [SCENE_SNOW] = STRENGTH_LIGHT, [SCENE_WATER] = STRENGTH_LIGHT, [SCENE_AIR] = STRENGTH_LIGHT}
#define USUAL {.looks_off = true, .show_hints = true, .fullscreen = true, .dock_at_edge = true, .white_buttons = true, .autosave = true, .skip_logos = true, .discord = true, .edges = EDGES_AUTOMATIC, .camera_speed = USUAL_SPEED, .mouse_speed = USUAL_SPEED, .swipe_speed = USUAL_SPEED, .music = SETTING_STEPS, .effects = SETTING_STEPS, .filter_strength = FILTER_MEDIUM, .scene = ALL_LIGHT}

settings_t settings = USUAL;
static const settings_t usual = USUAL;

const char *const settings_looks[LOOKS] = {"automatic", "xbox", "playstation", "switch", "steam"};
const char *const settings_languages[SETTING_LANGUAGES] = {"installed", "en", "de", "sv", "no", "fi", "cs", "hu"};

const char *const settings_rates[SETTING_RATES] = {"monitor", "30", "60", "90", "120", "144", "240", "unlimited"};
const char *const settings_qualities[SETTING_QUALITIES] = {"automatic", "low", "medium", "high", "highest"};
const char *const settings_resolutions[SETTING_RESOLUTIONS] = {"automatic", "50", "75", "100", "125", "150", "200"};
const char *const settings_sharpnesses[SETTING_SHARPNESSES] = {"automatic", "off", "4x", "16x"};
const char *const settings_dead_zones[DEAD_ZONES] = {"normal", "large", "small"};
const char *const settings_large_texts[LARGE_TEXTS] = {"automatic", "on", "off"};
const char *const settings_returns[SETTING_RETURNS] = {"soon", "later", "never"};
const picture_step_t settings_picture_steps[SETTING_STEPS_OF_PICTURE] = {{1, 0}, {2, 0}, {2, 1}, {3, 1}, {3, 2}, {3, 3}, {4, 3}, {5, 3}, {6, 3}};
const char *const settings_graphics[SETTING_GRAPHICS] = {"automatic", "directx9", "directx12", "vulkan"};
const char *const settings_huds[SETTING_HUDS] = {"off", "fps", "details"};
const char *const settings_edges[SETTING_EDGES] = {"off", "2x", "4x", "8x", "automatic"};

static const char *const strength_names[STRENGTHS] = {"off", "light", "medium", "high", "ultra"};
static const char *const grass_names[GRASSES] = {"off", "as_before", "light", "medium", "high", "ultra"};
static const char *const tracks_names[TRACKS] = {"off", "fade", "stay"};
static const char *const filter_names[FILTERS] = {"off", "season", "nostalgia"};
static const char *const filter_strengths[FILTER_STRENGTHS] = {"light", "medium", "high"};
static const char *const rain_names[RAINS] = {"off", "light", "medium", "strong"};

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
    {"bar_with_controller", &settings.hide_bar, NULL, "hidden", "shown"},
    {"reshade", &settings.reshade, NULL, "on", "off"},
    {"graphics", NULL, &settings.graphics, NULL, NULL, settings_graphics, SETTING_GRAPHICS},
    {"hud", NULL, &settings.hud, NULL, NULL, settings_huds, SETTING_HUDS},
    {"frame_rate", NULL, &settings.rate, NULL, NULL, settings_rates, SETTING_RATES},
    {"wheel_known", &settings.wheel_known, NULL, "yes", "no"},
    {"hints", &settings.show_hints, NULL, "on", "off"},
    {"speech_bubbles", &settings.plain_letters, NULL, "normal", "comic"},
    {"hints_known", NULL, &settings.hints, NULL, NULL},
    {"quality", NULL, &settings.quality, NULL, NULL, settings_qualities, SETTING_QUALITIES},
    {"quality_found", NULL, &settings.found, NULL, NULL},
    {"quality_lowered", NULL, &settings.lowered, NULL, NULL},
    {"resolution", NULL, &settings.resolution, NULL, NULL, settings_resolutions, SETTING_RESOLUTIONS},
    {"distant_textures", NULL, &settings.sharpness, NULL, NULL, settings_sharpnesses, SETTING_SHARPNESSES},
    {"dead_zone", NULL, &settings.dead_zone, NULL, NULL, settings_dead_zones, DEAD_ZONES},
    {"larger_texts", NULL, &settings.large_text, NULL, NULL, settings_large_texts, LARGE_TEXTS},
    {"camera_return", NULL, &settings.camera_return, NULL, NULL, settings_returns, SETTING_RETURNS},
    {"smooth_edges", NULL, &settings.edges, NULL, NULL, settings_edges, SETTING_EDGES},
    {"pixels", &settings.coarse, NULL, "original", "sharp"},
    {"remastered_plus", &settings.looks_off, NULL, "off", "on"},
    {"effects_choice", &settings.own_effects, NULL, "own", "automatic"},
    {"try_effects", &settings.try_effects, NULL, "on", "off"},
    {"effects_found", NULL, &settings.effects_found, NULL, NULL},
    {"effects_lowered", NULL, &settings.effects_lowered, NULL, NULL},
    {"measured", NULL, &settings.measured, NULL, NULL},
    {"measured_rows", NULL, &settings.measured_rows, NULL, NULL, NULL, MOST_MEASURED},
    {"measured_rate", NULL, &settings.measured_rate, NULL, NULL, NULL, MOST_MEASURED},
    {"light", NULL, &settings.scene[SCENE_LIGHT], NULL, NULL, strength_names, STRENGTHS},
    {"shadows", NULL, &settings.scene[SCENE_SHADOWS], NULL, NULL, strength_names, STRENGTHS},
    {"grass", NULL, &settings.scene[SCENE_GRASS], NULL, NULL, grass_names, GRASSES},
    {"wind", NULL, &settings.scene[SCENE_WIND], NULL, NULL, strength_names, STRENGTHS},
    {"tracks", NULL, &settings.scene[SCENE_TRACKS], NULL, NULL, tracks_names, TRACKS},
    {"snow", NULL, &settings.scene[SCENE_SNOW], NULL, NULL, strength_names, STRENGTHS},
    {"water", NULL, &settings.scene[SCENE_WATER], NULL, NULL, strength_names, STRENGTHS},
    {"lamps", NULL, &settings.scene[SCENE_LAMPS], NULL, NULL, strength_names, STRENGTHS},
    {"air", NULL, &settings.scene[SCENE_AIR], NULL, NULL, strength_names, STRENGTHS},
    {"bloom", NULL, &settings.scene[SCENE_BLOOM], NULL, NULL, strength_names, STRENGTHS},
    {"sun_rays", NULL, &settings.scene[SCENE_RAYS], NULL, NULL, strength_names, STRENGTHS},
    {"vignette", NULL, &settings.scene[SCENE_VIGNETTE], NULL, NULL, strength_names, STRENGTHS},
    {"depth_of_field", NULL, &settings.scene[SCENE_FOCUS], NULL, NULL, strength_names, STRENGTHS},
    {"filter", NULL, &settings.filter, NULL, NULL, filter_names, FILTERS},
    {"filter_strength", NULL, &settings.filter_strength, NULL, NULL, filter_strengths, FILTER_STRENGTHS},
    {"rain", NULL, &settings.rain, NULL, NULL, rain_names, RAINS},
    {"music", NULL, &settings.music, NULL, NULL},
    {"effects", NULL, &settings.effects, NULL, NULL},
};

static const char *const recommended[] = {"controls", "autosave", "logos", "vsync", "interface", "bar_with_controller", "larger_texts", "reshade", "graphics", "hud", "frame_rate", "quality", "resolution", "distant_textures", "camera_return", "smooth_edges", "pixels", "remastered_plus", "effects_choice", "shape", "light", "shadows", "grass", "wind", "tracks", "snow", "water", "lamps", "air", "bloom", "sun_rays", "vignette", "depth_of_field", "filter", "filter_strength", "rain"};

const char *const settings_scene_names[SCENE_LOOKS] = {"light", "shadows", "grass", "wind", "tracks", "snow", "water", "lamps", "air", "bloom", "sun_rays", "vignette", "depth_of_field"};

static const int presets[STRENGTHS][SCENE_LOOKS] = {
    [STRENGTH_LIGHT] = ALL_LIGHT,
    [STRENGTH_MEDIUM] = {[SCENE_LIGHT] = STRENGTH_MEDIUM, [SCENE_SHADOWS] = STRENGTH_LIGHT, [SCENE_GRASS] = GRASS_LIGHT, [SCENE_WIND] = STRENGTH_MEDIUM, [SCENE_TRACKS] = TRACKS_FADE, [SCENE_SNOW] = STRENGTH_MEDIUM, [SCENE_WATER] = STRENGTH_MEDIUM, [SCENE_LAMPS] = STRENGTH_LIGHT, [SCENE_AIR] = STRENGTH_MEDIUM, [SCENE_BLOOM] = STRENGTH_LIGHT},
    [STRENGTH_HIGH] = {[SCENE_LIGHT] = STRENGTH_HIGH, [SCENE_SHADOWS] = STRENGTH_HIGH, [SCENE_GRASS] = GRASS_HIGH, [SCENE_WIND] = STRENGTH_HIGH, [SCENE_TRACKS] = TRACKS_STAY, [SCENE_SNOW] = STRENGTH_HIGH, [SCENE_WATER] = STRENGTH_HIGH, [SCENE_LAMPS] = STRENGTH_HIGH, [SCENE_AIR] = STRENGTH_MEDIUM, [SCENE_BLOOM] = STRENGTH_MEDIUM, [SCENE_RAYS] = STRENGTH_LIGHT},
    [STRENGTH_ULTRA] = {[SCENE_LIGHT] = STRENGTH_ULTRA, [SCENE_SHADOWS] = STRENGTH_ULTRA, [SCENE_GRASS] = GRASS_ULTRA, [SCENE_WIND] = STRENGTH_ULTRA, [SCENE_TRACKS] = TRACKS_STAY, [SCENE_SNOW] = STRENGTH_ULTRA, [SCENE_WATER] = STRENGTH_ULTRA, [SCENE_LAMPS] = STRENGTH_ULTRA, [SCENE_AIR] = STRENGTH_HIGH, [SCENE_BLOOM] = STRENGTH_MEDIUM, [SCENE_RAYS] = STRENGTH_MEDIUM},
};
static const bool built[SCENE_LOOKS] = {[SCENE_LIGHT] = true, [SCENE_SHADOWS] = true, [SCENE_GRASS] = true, [SCENE_WIND] = true, [SCENE_TRACKS] = true, [SCENE_SNOW] = true, [SCENE_WATER] = true, [SCENE_LAMPS] = true, [SCENE_AIR] = true, [SCENE_BLOOM] = true, [SCENE_RAYS] = true, [SCENE_VIGNETTE] = true, [SCENE_FOCUS] = true};

int settings_look_levels(scene_look_t look)
{
    return look == SCENE_GRASS ? GRASSES : look == SCENE_TRACKS ? TRACKS : STRENGTHS;
}

bool settings_look_is_built(scene_look_t look)
{
    return settings.try_effects && built[look];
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
    return settings.coarse ? EDITION_ORIGINAL : settings.try_effects && !settings.looks_off && has_amounts() ? EDITION_REMASTERED_PLUS : EDITION_REMASTERED;
}

const int *settings_looks_of_plus(void)
{
    return has_amounts() ? settings.scene : presets[settings_suggested()];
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
        settings.own_effects = false;
    settings_follow_effects();
    if (style == STYLE_ORIGINAL_PLUS)
        settings.pack[0] = 0;
    else if (style != STYLE_ORIGINAL && !settings.pack[0])
        SDL_strlcpy(settings.pack, last_pack[0] ? last_pack : pack, sizeof settings.pack);
}

void settings_switch_hints(void)
{
    settings.show_hints = !settings.show_hints;
    if (settings.show_hints) {
        settings.hints = 0;
        settings.wheel_known = false;
    }
}

play_way_t settings_way(void)
{
    const style_t style = settings_style();
    return style == STYLE_ORIGINAL ? WAY_ORIGINAL : style == STYLE_ORIGINAL_PLUS ? WAY_NOSTALGIA : WAY_REMASTERED;
}

void settings_use_way(play_way_t way, const char *pack)
{
    static const style_t styles[WAYS] = {STYLE_ORIGINAL, STYLE_ORIGINAL_PLUS, STYLE_REMASTERED};
    const bool old = way == WAY_ORIGINAL;
    if (old != settings.coarse)
        settings.classic = settings.old_shape = old;
    if (old)
        settings.modern_bar = false;
    settings_use_style(styles[way], pack);
}

void settings_next_style(int step, const char *pack, bool with_looks)
{
    style_t style = settings_style();
    const bool as_chosen_first = style == STYLE_ORIGINAL && settings.classic && settings.old_shape;
    do
        style = (style_t)(((int)style + step + STYLES) % STYLES);
    while ((style == STYLE_REMASTERED && !pack[0]) || (style == STYLE_REMASTERED_PLUS && !with_looks));
    settings_use_style(style, pack);
    if (as_chosen_first)
        settings.classic = settings.old_shape = settings.coarse;
}

strength_t settings_strength(void)
{
    for (int found = STRENGTH_LIGHT; found < STRENGTHS; found++)
        if (!memcmp(settings.scene, presets[found], sizeof settings.scene))
            return (strength_t)found;
    return STRENGTHS;
}

void settings_use_strength(strength_t strength)
{
    memcpy(settings.scene, presets[strength], sizeof settings.scene);
}

const int *settings_preset(strength_t strength)
{
    return presets[strength];
}

strength_t settings_suggested(void)
{
    static const strength_t of_level[] = {STRENGTH_LIGHT, STRENGTH_LIGHT, STRENGTH_LIGHT, STRENGTH_MEDIUM, STRENGTH_HIGH};
    if (settings.effects_found)
        return (strength_t)SDL_clamp(settings.effects_found, STRENGTH_LIGHT, STRENGTH_ULTRA);
    return of_level[SDL_clamp(settings.found, 0, (int)SDL_arraysize(of_level) - 1)];
}

static bool lower_dearest(void)
{
    static const struct {
        scene_look_t look;
        int from;
    } dearest[] = {{SCENE_GRASS, GRASS_ULTRA}, {SCENE_SHADOWS, STRENGTH_ULTRA}, {SCENE_LIGHT, STRENGTH_ULTRA}, {SCENE_SHADOWS, STRENGTH_HIGH}, {SCENE_LIGHT, STRENGTH_HIGH}, {SCENE_GRASS, GRASS_HIGH},
                   {SCENE_RAYS, STRENGTH_LIGHT}, {SCENE_AIR, STRENGTH_HIGH}, {SCENE_SNOW, STRENGTH_HIGH}, {SCENE_GRASS, GRASS_MEDIUM}, {SCENE_SHADOWS, STRENGTH_MEDIUM}, {SCENE_SHADOWS, STRENGTH_LIGHT},
                   {SCENE_GRASS, GRASS_LIGHT}, {SCENE_AIR, STRENGTH_LIGHT}, {SCENE_SNOW, STRENGTH_LIGHT}, {SCENE_BLOOM, STRENGTH_LIGHT}, {SCENE_GRASS, GRASS_AS_BEFORE}, {SCENE_LAMPS, STRENGTH_LIGHT}, {SCENE_WATER, STRENGTH_LIGHT}};
    for (size_t i = 0; i < SDL_arraysize(dearest); i++)
        if (settings.scene[dearest[i].look] >= dearest[i].from) {
            settings.scene[dearest[i].look]--;
            return true;
        }
    return false;
}

void settings_follow_effects(void)
{
    if (settings.own_effects)
        return;
    settings_use_strength(settings_suggested());
    for (int i = 0; i < settings.effects_lowered; i++)
        lower_dearest();
}

bool settings_lower_effects(void)
{
    if (settings.own_effects || settings.effects_lowered >= SETTING_STEPS || !lower_dearest())
        return false;
    settings.effects_lowered++;
    return true;
}

void settings_next_strength(int step)
{
    strength_t now = settings_strength();
    int at = !settings.own_effects ? 0 : now != STRENGTHS ? (int)now : step > 0 ? STRENGTHS - 1 : 0;
    at = (at + step + STRENGTHS) % STRENGTHS;
    settings.own_effects = at != 0;
    if (at) {
        settings_use_strength((strength_t)at);
        return;
    }
    settings.effects_lowered = 0;
    settings_follow_effects();
}

void settings_next_look(scene_look_t look, int step)
{
    int count = settings_look_levels(look);
    settings.own_effects = true;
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

static bool is_effect(const entry_t *entry)
{
    return entry->number >= settings.scene && entry->number < settings.scene + SCENE_LOOKS;
}

static bool needs_effects(const entry_t *entry)
{
    return is_effect(entry) || entry->flag == &settings.looks_off || entry->flag == &settings.own_effects || entry->number == &settings.filter || entry->number == &settings.filter_strength || entry->number == &settings.rain;
}

static bool is_usual(const entry_t *entry)
{
    if ((is_effect(entry) && !settings.own_effects) || (needs_effects(entry) && !settings.try_effects))
        return true;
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
    settings.lowered = settings.effects_lowered = 0;
    settings.pack[0] = 0;
    settings_follow_effects();
}

static const char *const groups[GROUPS][32] = {
    [GROUP_GRAPHICS] = {"pixels", "remastered_plus", "effects_choice", "light", "shadows", "grass", "wind", "tracks", "snow", "water", "lamps", "air", "quality", "resolution", "distant_textures", "smooth_edges", "reshade", "graphics", "bloom", "sun_rays", "vignette", "depth_of_field", "filter", "filter_strength", "rain"},
    [GROUP_DISPLAY] = {"fullscreen", "shape", "menu_bar", "dock_at_edge", "vsync", "hud", "frame_rate"},
    [GROUP_SOUND] = {"music", "effects"},
    [GROUP_CONTROLS] = {"controls", "camera_speed", "mouse_speed", "trackpad_speed", "invert_camera", "dead_zone", "button_pictures", "buttons", "camera_return"},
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
        settings.lowered = settings.effects_lowered = 0;
        settings.pack[0] = 0;
        settings_follow_effects();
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
    if (!strcmp(name, "looks") || !strcmp(name, "unfinished_effects"))
        return true;
    if (!strcmp(name, "winter_mood")) {
        if (!strcmp(value, "on") && !settings.filter)
            settings.filter = FILTER_SEASON;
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
            *entry->number = SDL_clamp(SDL_atoi(value), 0, entry->count ? entry->count : SETTING_STEPS);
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

const char *settings_times(char *text, size_t size, float scale, bool comma)
{
    SDL_snprintf(text, size, "%.2f", (double)scale);
    size_t length = SDL_strlen(text);
    while (length && text[length - 1] == '0')
        text[--length] = 0;
    if (length && text[length - 1] == '.')
        text[--length] = 0;
    char *point = SDL_strchr(text, '.');
    if (point && comma)
        *point = ',';
    SDL_strlcat(text, "x", size);
    return text;
}

float settings_text_factor(float lines)
{
    return settings.large_text == LARGE_TEXT_ON || (settings.large_text != LARGE_TEXT_OFF && !settings.coarse && lines <= SMALL_SCREEN) ? LARGER_TEXT : 1.0f;
}

float settings_dead_zone(void)
{
    static const float parts[DEAD_ZONES] = {0.15f, 0.25f, 0.10f};
    return parts[settings.dead_zone];
}

float settings_mouse_factor(void)
{
    return speed_factor(settings.mouse_speed);
}

float settings_swipe_factor(void)
{
    return speed_factor(settings.swipe_speed);
}
