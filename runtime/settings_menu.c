#include "settings_menu.h"

#include <SDL3/SDL.h>
#include <string.h>
#include <windows.h>

#include "controls.h"
#include "display.h"
#include "dock.h"
#include "draft.h"
#include "effects.h"
#include "engine.h"
#include "engine_info.h"
#include "film.h"
#include "focus.h"
#include "gamepad.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "pace.h"
#include "pad_state.h"
#include "prompts.h"
#include "quality.h"
#include "quest_log.h"
#include "saving.h"
#include "settings.h"
#include "packs.h"
#include "sound.h"
#include "trial.h"
#include "view.h"
#include "words.h"

#define WIDEST_SUPPORTED 1.8f
#define ROWS 16
#define PARTS 24
#define ENTRY "SettingsEntry"
#define SAVE_ENTRY "SettingsSave"
#define ROW "SettingsRow"
#define ROW_NAME ROW "%02d"
#define SAID 1500
#define ROW_LEFT 525.0f
#define ROW_WIDTH 430.0f
#define ROW_TOP 118.0f
#define ROW_HEIGHT 46.0f
#define ROWS_HEIGHT 600.0f
#define CAPTURE_TIME 8000
#define SETTLING 5
#define QUESTION_LINE 2
#define QUESTION_WIDER 32.0f
#define LONGEST_ROW 28
#define LESS "SettingsLess"
#define MORE "SettingsMore"
#define LETTER_WIDTH 20.3f
#define ARROW_WIDTH 30.0f
#define ARROW_GAP 8.0f
#define PICTURE_ASIDE 140.0f
#define ROWS_ASIDE 60.0f
#define ASIDE_SPEED 14.0f

typedef enum { PAGE_CLOSED, PAGE_MAIN, PAGE_GRAPHICS, PAGE_EACH, PAGE_WEATHER, PAGE_DISPLAY, PAGE_SOUND, PAGE_CONTROLS, PAGE_KEYS, PAGE_KEYBOARD, PAGE_PAD_WORLD, PAGE_PAD_MENUS, PAGE_PAD_EXTRA, PAGE_GAME, PAGE_QUESTION, PAGE_ASK, PAGE_TAKEN, PAGES } page_t;
typedef enum { ITEM_BACK, ITEM_APPLY, ITEM_RESET, ITEM_GRAPHICS, ITEM_EACH, ITEM_WEATHER, ITEM_DISPLAY, ITEM_SOUND, ITEM_CONTROLS, ITEM_KEYS, ITEM_KEYBOARD, ITEM_PAD_WORLD, ITEM_PAD_MENUS, ITEM_PAD_EXTRA, ITEM_GAME,
               ITEM_LANGUAGE, ITEM_AUTOSAVE, ITEM_BAR, ITEM_BAR_HIDES, ITEM_LARGER_TEXTS, ITEM_BUBBLES, ITEM_HINTS, ITEM_CLASSIC, ITEM_SPEED, ITEM_MOUSE_SPEED, ITEM_SWIPE_SPEED, ITEM_INVERT, ITEM_STICKS, ITEM_DEAD_ZONE, ITEM_VIBRATION, ITEM_LOOK, ITEM_COLOR,
               ITEM_STYLE, ITEM_STRENGTH, ITEM_TEXTURES, ITEM_QUALITY, ITEM_RESOLUTION, ITEM_EDGES, ITEM_SCREEN, ITEM_SHAPE, ITEM_DOCK, ITEM_RATE, ITEM_SHOW_RATE,
               ITEM_MUSIC, ITEM_EFFECTS, ITEM_FILTER, ITEM_FILTER_STRENGTH, ITEM_RAIN, ITEM_TRIAL, ITEM_SCENE, ITEM_SCENE_END = ITEM_SCENE + SCENE_LOOKS } item_t;
typedef enum { ROW_HEADING, ROW_FIRST, ROW_SECOND, ROW_THIRD } question_row_t;

typedef struct {
    const char *function;
    word_t word;
    const char *game_word;
} binding_t;

static const item_t rows[PAGES][ROWS] = {
    [PAGE_MAIN] = {ITEM_GRAPHICS, ITEM_DISPLAY, ITEM_SOUND, ITEM_CONTROLS, ITEM_KEYS, ITEM_GAME},
    [PAGE_GRAPHICS] = {ITEM_STYLE, ITEM_STRENGTH, ITEM_TEXTURES, ITEM_QUALITY, ITEM_RESOLUTION, ITEM_EDGES, ITEM_TRIAL, ITEM_EACH, ITEM_WEATHER, ITEM_RESET, ITEM_APPLY},
    [PAGE_EACH] = {ITEM_SCENE + SCENE_LIGHT, ITEM_SCENE + SCENE_SHADOWS, ITEM_SCENE + SCENE_GRASS, ITEM_SCENE + SCENE_WIND, ITEM_SCENE + SCENE_TRACKS, ITEM_SCENE + SCENE_SNOW, ITEM_SCENE + SCENE_WATER, ITEM_SCENE + SCENE_LAMPS, ITEM_SCENE + SCENE_AIR, ITEM_APPLY},
    [PAGE_WEATHER] = {ITEM_FILTER, ITEM_FILTER_STRENGTH, ITEM_RAIN, ITEM_SCENE + SCENE_BLOOM, ITEM_SCENE + SCENE_RAYS, ITEM_SCENE + SCENE_VIGNETTE, ITEM_SCENE + SCENE_FOCUS, ITEM_APPLY},
    [PAGE_DISPLAY] = {ITEM_SCREEN, ITEM_SHAPE, ITEM_DOCK, ITEM_RATE, ITEM_SHOW_RATE, ITEM_RESET, ITEM_APPLY},
    [PAGE_SOUND] = {ITEM_MUSIC, ITEM_EFFECTS},
    [PAGE_CONTROLS] = {ITEM_CLASSIC, ITEM_SPEED, ITEM_MOUSE_SPEED, ITEM_SWIPE_SPEED, ITEM_INVERT, ITEM_STICKS, ITEM_DEAD_ZONE, ITEM_VIBRATION, ITEM_LOOK, ITEM_COLOR},
    [PAGE_KEYS] = {ITEM_KEYBOARD, ITEM_PAD_WORLD, ITEM_PAD_MENUS, ITEM_PAD_EXTRA},
    [PAGE_GAME] = {ITEM_LANGUAGE, ITEM_AUTOSAVE, ITEM_BAR, ITEM_BAR_HIDES, ITEM_LARGER_TEXTS, ITEM_BUBBLES, ITEM_HINTS},
};
static const struct {
    page_t page, above;
    item_t item;
} branches[] = {
    {PAGE_GRAPHICS, PAGE_MAIN, ITEM_GRAPHICS}, {PAGE_EACH, PAGE_GRAPHICS, ITEM_EACH}, {PAGE_WEATHER, PAGE_GRAPHICS, ITEM_WEATHER}, {PAGE_DISPLAY, PAGE_MAIN, ITEM_DISPLAY}, {PAGE_SOUND, PAGE_MAIN, ITEM_SOUND},
    {PAGE_CONTROLS, PAGE_MAIN, ITEM_CONTROLS}, {PAGE_KEYS, PAGE_MAIN, ITEM_KEYS}, {PAGE_KEYBOARD, PAGE_KEYS, ITEM_KEYBOARD}, {PAGE_PAD_WORLD, PAGE_KEYS, ITEM_PAD_WORLD}, {PAGE_PAD_MENUS, PAGE_KEYS, ITEM_PAD_MENUS}, {PAGE_PAD_EXTRA, PAGE_KEYS, ITEM_PAD_EXTRA}, {PAGE_GAME, PAGE_MAIN, ITEM_GAME},
};
static const binding_t keyboard[] = {
    {"forward", WORD_FORWARD, NULL}, {"back", WORD_BACKWARD, NULL}, {"left", WORD_LEFT, NULL},
    {"right", WORD_RIGHT, NULL},     {"jump", WORD_JUMP, NULL},     {"brake", WORD_STOP, NULL},
    {"sprint", WORD_SPRINT, NULL},   {"menu", WORDS, "MAIN_MENU"},  {"map", WORDS, "MAP"},
};
static const binding_t pad_world[] = {
    {"click", WORD_USE, NULL},     {"jump", WORD_JUMP, NULL},     {"faster", WORD_FASTER, NULL},           {"slower", WORD_SLOWER, NULL},
    {"brake", WORD_REAR, NULL},    {"sprint", WORD_SPRINT, NULL}, {"keep_sprint", WORD_KEEP_SPRINT, NULL}, {"behind", WORD_BEHIND, NULL},
};
static const binding_t pad_menus[] = {
    {"cancel", WORD_CLOSE, NULL},     {"menu", WORDS, "MAIN_MENU"}, {"map", WORDS, "MAP"},      {"windows", WORD_WINDOWS, NULL},
    {"previous", WORD_PREVIOUS, NULL}, {"next", WORD_NEXT, NULL},    {"wheel", WORD_WHEEL, NULL},
};
static const binding_t pad_extra[] = {
    {"bag", WORD_BAG, NULL}, {"rider", WORD_RIDER, NULL}, {"horse", WORD_HORSE, NULL}, {"quests", WORDS, "GUI_QUESTLOG"}, {"medals", WORDS, "MEDALS"},
    {"help", WORD_HELP, NULL},   {"save", WORDS, "SAVE"},     {"photo", WORD_TAKE_PHOTO, NULL}, {"old_picture", WORD_NEXT_STYLE, NULL}, {"show_frame_rate", WORD_SHOW_RATE, NULL},
};

static page_t page, asked_from;
static item_t shown[ROWS];
static int shown_count;
static Uint64 applied_at;
static bool just_opened;
static int letters[ROWS];
static bool asked;
static int waiting = -1;
static struct {
    int row, input;
    const char *by;
} taken;
static bool released, chosen;
static DWORD waiting_since, saved_at;

static uint32_t find_menu(void)
{
    return engine_info.engine_object ? view_find(MEM32(engine_info.engine_object), "MainMenu") : 0;
}

static uint32_t child_of(uint32_t menu, const char *name)
{
    for (uint32_t i = 0; menu && i < view_child_count(menu); i++)
        if (view_child(menu, i) && !strcmp(view_name(view_child(menu, i)), name))
            return view_child(menu, i);
    return 0;
}

static uint32_t row_object(uint32_t menu, int number)
{
    char name[24];
    SDL_snprintf(name, sizeof name, ROW_NAME, number);
    return child_of(menu, name);
}

static int bindings_of_page(const binding_t **bindings)
{
    static const struct {
        page_t page;
        const binding_t *bindings;
        int count;
    } lists[] = {{PAGE_KEYBOARD, keyboard, SDL_arraysize(keyboard)}, {PAGE_PAD_WORLD, pad_world, SDL_arraysize(pad_world)},
                 {PAGE_PAD_EXTRA, pad_extra, SDL_arraysize(pad_extra)}, {PAGE_PAD_MENUS, pad_menus, SDL_arraysize(pad_menus)}};
    size_t i = 0;
    while (i + 1 < SDL_arraysize(lists) && lists[i].page != page)
        i++;
    *bindings = lists[i].bindings;
    return lists[i].count;
}

static bool is_pad_page(void)
{
    return page == PAGE_PAD_WORLD || page == PAGE_PAD_MENUS || page == PAGE_PAD_EXTRA;
}

static bool has_items(void)
{
    return page < PAGES && page != PAGE_CLOSED && rows[page][0] != ITEM_BACK;
}

static bool is_question(void)
{
    return page == PAGE_QUESTION || page == PAGE_ASK || page == PAGE_TAKEN;
}

static bool is_drafted(void)
{
    return page == PAGE_GRAPHICS || page == PAGE_EACH || page == PAGE_WEATHER || page == PAGE_DISPLAY;
}

static group_t group_of_page(void)
{
    return page == PAGE_DISPLAY ? GROUP_DISPLAY : GROUP_GRAPHICS;
}

static bool is_scene(item_t item)
{
    return item >= ITEM_SCENE && item < ITEM_SCENE_END;
}

static bool is_offered(item_t item)
{
    style_t style = settings_style();
    if (is_scene(item))
        return style == STYLE_REMASTERED_PLUS && settings_look_is_built((scene_look_t)(item - ITEM_SCENE));
    switch (item) {
    case ITEM_STRENGTH:
    case ITEM_TRIAL:
    case ITEM_EACH: return style == STYLE_REMASTERED_PLUS;
    case ITEM_WEATHER: return effects_possible();
    case ITEM_FILTER_STRENGTH: return settings.filter;
    case ITEM_TEXTURES: return style != STYLE_ORIGINAL && packs_count();
    case ITEM_QUALITY:
    case ITEM_RESOLUTION:
    case ITEM_EDGES: return style != STYLE_ORIGINAL;
    case ITEM_DOCK:
    case ITEM_SWIPE_SPEED: return HAS_DOCK || gamepad_has_touchpads();
    case ITEM_RESET: return !settings_group_is_usual(group_of_page());
    case ITEM_APPLY: return applied_at || draft_is_changed();
    default: return true;
    }
}

static void find_shown(void)
{
    shown_count = 0;
    for (int i = 0; has_items() && rows[page][i] != ITEM_BACK; i++)
        if (is_offered(rows[page][i]))
            shown[shown_count++] = rows[page][i];
}

static int row_count(void)
{
    const binding_t *bindings;
    if (is_question())
        return page == PAGE_QUESTION && packs_count() ? ROW_THIRD + 1 : ROW_THIRD;
    if (has_items())
        return shown_count + 1;
    bool usual = page == PAGE_PAD_EXTRA ? controls_extras_are_usual() : controls_are_usual(is_pad_page());
    return bindings_of_page(&bindings) + !usual + 1;
}

static const char *row_name(item_t item)
{
    static char name[24];
    int number = 0;
    while (number < shown_count && shown[number] != item)
        number++;
    SDL_snprintf(name, sizeof name, ROW_NAME, number);
    return name;
}

static const char *on_off(bool on)
{
    return word(on ? WORD_ON : WORD_OFF);
}

static const char *look_name(void)
{
    static const char *const names[LOOKS] = {NULL, "Xbox", "PlayStation", "Switch", "Steam"};
    return settings.look == LOOK_AUTOMATIC ? word(WORD_AUTOMATIC) : names[settings.look];
}

static void rate_text(char *text, size_t size)
{
    if (settings.rate == RATE_MONITOR && !options.seconds)
        SDL_snprintf(text, size, "%s: %s (%d)", word(WORD_RATE), word(settings.measured_rate ? WORD_AUTOMATIC : WORD_MONITOR), (int)(pace_rate() + 0.5f));
    else
        SDL_snprintf(text, size, "%s: %s", word(WORD_RATE), settings.rate == RATE_MONITOR ? word(WORD_MONITOR) : settings.rate == RATE_UNLIMITED ? word(WORD_UNLIMITED) : settings_rates[settings.rate]);
}

static const char *edges_name(int edges)
{
    return edges ? settings_edges[edges] : word(WORD_OFF);
}

static void quality_text(char *text, size_t size)
{
    const char *level = word((word_t)(WORD_LOW + quality_level()));
    if (settings.quality)
        SDL_snprintf(text, size, "%s: %s", word(WORD_QUALITY), level);
    else
        SDL_snprintf(text, size, "%s: %s (%s)", word(WORD_QUALITY), word(WORD_AUTOMATIC), level);
}

static void resolution_text(char *text, size_t size)
{
    char times[16];
    settings_times(times, sizeof times, display_wanted_scale(), words_language() != 0);
    if (settings.resolution)
        SDL_snprintf(text, size, "%s: %s", word(WORD_RESOLUTION), times);
    else
        SDL_snprintf(text, size, "%s: %s (%s)", word(WORD_RESOLUTION), word(WORD_AUTOMATIC), times);
}

static const char *style_name(void)
{
    static const char *const names[STYLES] = {"Original", NULL, "Remastered", "Remastered+"};
    style_t style = settings_style();
    return names[style] ? names[style] : word(WORD_OLD_TEXTURES);
}

static const char *strength_name(strength_t strength)
{
    static const word_t names[STRENGTHS + 1] = {WORD_OFF, WORD_LIGHTLY, WORD_MEDIUM, WORD_HIGH, WORD_ULTRA, WORD_OWN};
    return word(names[strength]);
}

static const char *look_strength(scene_look_t look)
{
    static const word_t grass[GRASSES] = {WORD_OFF, WORD_AS_BEFORE, WORD_LIGHTLY, WORD_MEDIUM, WORD_HIGH, WORD_ULTRA}, tracks[TRACKS] = {WORD_OFF, WORD_FADE, WORD_STAY};
    int level = settings.scene[look];
    return look == SCENE_GRASS ? word(grass[level]) : look == SCENE_TRACKS ? word(tracks[level]) : strength_name((strength_t)level);
}

static const char *screen_name(void)
{
    if (!settings.fullscreen)
        return word(WORD_WINDOW);
    return word(HAS_DOCK && settings.half_fullscreen ? WORD_BORDERLESS : WORD_FULLSCREEN);
}

static void change_screen(int step)
{
    int count = HAS_DOCK ? 3 : 2, now = !settings.fullscreen ? 0 : settings.half_fullscreen ? 1 : count - 1;
    now = (now + step + count) % count;
    settings.fullscreen = now != 0;
    if (HAS_DOCK && now)
        settings.half_fullscreen = now == 1;
}

static bool is_number(item_t item)
{
    return item == ITEM_SPEED || item == ITEM_MOUSE_SPEED || item == ITEM_SWIPE_SPEED || item == ITEM_MUSIC || item == ITEM_EFFECTS;
}

static void show_shape(char *text, size_t size)
{
    RECT area;
    display_client_area(display_window(), &area);
    if (settings.old_shape)
        SDL_snprintf(text, size, "%s: %s 4:3", word(WORD_SHAPE), word(WORD_ORIGINAL));
    else if ((float)area.right > (float)area.bottom * WIDEST_SUPPORTED)
        SDL_snprintf(text, size, "%s: %s (%s)", word(WORD_SHAPE), word(WORD_AUTOMATIC), word(WORD_TEST));
    else
        SDL_snprintf(text, size, "%s: %s", word(WORD_SHAPE), word(WORD_AUTOMATIC));
}

static void item_text(item_t item, char *text, size_t size)
{
    static const word_t scene[SCENE_LOOKS] = {WORD_LIGHT, WORD_SHADOWS, WORD_GRASS, WORD_WIND, WORD_TRACKS, WORD_SNOW, WORD_WATER, WORD_LAMPS, WORD_AIR, WORD_BLOOM, WORD_RAYS, WORD_VIGNETTE, WORD_FOCUS};
    static const word_t filters[FILTERS] = {WORD_OFF, WORD_SEASON, WORD_NOSTALGIA}, powers[FILTER_STRENGTHS] = {WORD_LIGHTLY, WORD_MEDIUM, WORD_HIGH}, rains[RAINS] = {WORD_OFF, WORD_LIGHTLY, WORD_MEDIUM, WORD_STRONG};
    if (is_scene(item)) {
        SDL_snprintf(text, size, "%s: %s", word(scene[item - ITEM_SCENE]), look_strength((scene_look_t)(item - ITEM_SCENE)));
        return;
    }
    switch (item) {
    case ITEM_APPLY: SDL_strlcpy(text, word(applied_at ? WORD_APPLIED : WORD_APPLY), size); break;
    case ITEM_RESET: SDL_strlcpy(text, word(WORD_RESET), size); break;
    case ITEM_GRAPHICS: SDL_strlcpy(text, word(WORD_GRAPHICS), size); break;
    case ITEM_EACH: SDL_strlcpy(text, word(WORD_EACH), size); break;
    case ITEM_WEATHER: SDL_strlcpy(text, word(WORD_WEATHER_PAGE), size); break;
    case ITEM_FILTER: SDL_snprintf(text, size, "%s: %s", word(WORD_FILTER), word(filters[settings.filter])); break;
    case ITEM_FILTER_STRENGTH: SDL_snprintf(text, size, "%s: %s", word(WORD_FILTER_STRENGTH), word(powers[settings.filter_strength])); break;
    case ITEM_RAIN: SDL_snprintf(text, size, "%s: %s", word(WORD_RAIN), word(rains[settings.rain])); break;
    case ITEM_TRIAL: SDL_snprintf(text, size, "%s: %s", word(WORD_TRIAL), word(trial_is_asked() ? WORD_IN_GAME : WORD_START)); break;
    case ITEM_DISPLAY: SDL_strlcpy(text, word(WORD_DISPLAY), size); break;
    case ITEM_SOUND: SDL_strlcpy(text, word(WORD_SOUND), size); break;
    case ITEM_CONTROLS: SDL_strlcpy(text, word(WORD_CONTROLS), size); break;
    case ITEM_KEYS: SDL_strlcpy(text, word(WORD_KEYS), size); break;
    case ITEM_KEYBOARD: SDL_strlcpy(text, word(WORD_KEYBOARD), size); break;
    case ITEM_PAD_WORLD: SDL_strlcpy(text, word(WORD_PAD_WORLD), size); break;
    case ITEM_PAD_MENUS: SDL_strlcpy(text, word(WORD_PAD_MENUS), size); break;
    case ITEM_PAD_EXTRA: SDL_strlcpy(text, word(WORD_PAD_EXTRA), size); break;
    case ITEM_GAME: SDL_strlcpy(text, word(WORD_GAME), size); break;
    case ITEM_LANGUAGE: SDL_snprintf(text, size, "%s: %s", word(WORD_LANGUAGE), words_language_name()); break;
    case ITEM_AUTOSAVE: SDL_snprintf(text, size, "%s: %s", word(WORD_AUTOSAVE), on_off(settings.autosave)); break;
    case ITEM_BAR: SDL_snprintf(text, size, "%s: %s", word(WORD_BAR), word(settings.modern_bar ? WORD_MODERN : WORD_ORIGINAL)); break;
    case ITEM_CLASSIC: SDL_snprintf(text, size, "%s: %s", word(WORD_CONTROLS), word(settings.classic ? WORD_ORIGINAL : WORD_MODERN)); break;
    case ITEM_SPEED: SDL_snprintf(text, size, "%s: %d", word(WORD_CAMERA_SPEED), settings.camera_speed); break;
    case ITEM_MOUSE_SPEED: SDL_snprintf(text, size, "%s: %d", word(WORD_MOUSE_SPEED), settings.mouse_speed); break;
    case ITEM_SWIPE_SPEED: SDL_snprintf(text, size, "%s: %d", word(WORD_SWIPE_SPEED), settings.swipe_speed); break;
    case ITEM_INVERT: SDL_snprintf(text, size, "%s: %s", word(WORD_INVERT_CAMERA), on_off(settings.invert_camera)); break;
    case ITEM_STICKS: SDL_snprintf(text, size, "%s: %s", word(WORD_SWAP_STICKS), on_off(settings.swap_sticks)); break;
    case ITEM_BAR_HIDES: SDL_snprintf(text, size, "%s: %s", word(WORD_BAR_HIDES), word(settings.hide_bar ? WORD_OFF : WORD_ON)); break;
    case ITEM_LARGER_TEXTS: SDL_snprintf(text, size, "%s: %s", word(WORD_LARGER_TEXTS), word(settings.large_text == LARGE_TEXT_ON ? WORD_ON : settings.large_text == LARGE_TEXT_OFF ? WORD_OFF : WORD_AUTOMATIC)); break;
    case ITEM_BUBBLES: SDL_snprintf(text, size, "%s: %s", word(WORD_BUBBLES), word(settings.plain_letters ? WORD_PLAIN : WORD_COMIC)); break;
    case ITEM_HINTS: SDL_snprintf(text, size, "%s: %s", word(WORD_HINTS), on_off(settings.show_hints)); break;
    case ITEM_DEAD_ZONE: SDL_snprintf(text, size, "%s: %s", word(WORD_DEAD_ZONE), word((word_t)(WORD_USUAL_SIZE + settings.dead_zone))); break;
    case ITEM_VIBRATION: SDL_snprintf(text, size, "%s: %s", word(WORD_VIBRATION), on_off(gamepad_vibration)); break;
    case ITEM_LOOK: SDL_snprintf(text, size, "%s: %s", word(WORD_BUTTON_LOOK), look_name()); break;
    case ITEM_COLOR: SDL_snprintf(text, size, "%s: %s", word(WORD_BUTTON_COLOR), word(settings.white_buttons ? WORD_WHITE : WORD_COLORED)); break;
    case ITEM_STYLE: SDL_snprintf(text, size, "%s: %s", word(WORD_STYLE), style_name()); break;
    case ITEM_STRENGTH: SDL_snprintf(text, size, settings.own_effects ? "%s: %s" : "%s: auto (%s)", word(WORD_STRENGTH), strength_name(settings.own_effects ? settings_strength() : settings_suggested())); break;
    case ITEM_TEXTURES: SDL_snprintf(text, size, "%s: %s", word(WORD_TEXTURES), settings.pack[0] ? settings.pack : word(WORD_ORIGINAL)); break;
    case ITEM_QUALITY: quality_text(text, size); break;
    case ITEM_RESOLUTION: resolution_text(text, size); break;
    case ITEM_EDGES: SDL_snprintf(text, size, settings.edges == EDGES_AUTOMATIC ? "%s: %s (%s)" : "%s: %s", word(WORD_EDGES), settings.edges == EDGES_AUTOMATIC ? word(WORD_AUTOMATIC) : edges_name(settings.edges), edges_name((int)quality_level())); break;
    case ITEM_SCREEN: SDL_snprintf(text, size, HAS_DOCK ? "%s: %s" : "%s: %s (F11)", word(WORD_MODE), screen_name()); break;
    case ITEM_SHAPE: show_shape(text, size); break;
    case ITEM_DOCK: SDL_snprintf(text, size, "%s: %s", word(WORD_DOCK), on_off(settings.dock_at_edge)); break;
    case ITEM_RATE: rate_text(text, size); break;
    case ITEM_SHOW_RATE: SDL_snprintf(text, size, "%s: %s", word(WORD_SHOW_RATE), settings.hud == HUD_FPS ? "FPS" : word(settings.hud ? WORD_DETAILS : WORD_OFF)); break;
    case ITEM_MUSIC: SDL_snprintf(text, size, "%s: %d", word(WORD_MUSIC), settings.music); break;
    case ITEM_EFFECTS: SDL_snprintf(text, size, "%s: %d", word(WORD_EFFECT_SOUNDS), settings.effects); break;
    default: SDL_strlcpy(text, word(WORD_BACK), size); break;
    }
}

static void shorten(char *text)
{
    if (SDL_utf8strlen(text) <= LONGEST_ROW)
        return;
    if (options.seconds)
        log_line("menu: %d letters are too many: %s", (int)SDL_utf8strlen(text), text);
    char *end = text;
    for (int i = 0; i < LONGEST_ROW - 3; i++)
        SDL_StepUTF8((const char **)&end, NULL);
    if (settings.pack[0] && strstr(text, settings.pack))
        SDL_strlcpy(end, "...", 4);
}

static const char *name_of_binding(const binding_t *binding)
{
    return binding->game_word ? word_of_game(binding->game_word, "?") : word(binding->word);
}

static const char *name_of_function(const char *function)
{
    static const struct {
        const binding_t *bindings;
        size_t count;
    } lists[] = {{pad_world, SDL_arraysize(pad_world)}, {pad_menus, SDL_arraysize(pad_menus)}, {pad_extra, SDL_arraysize(pad_extra)}};
    for (size_t i = 0; i < SDL_arraysize(lists); i++)
        for (size_t k = 0; k < lists[i].count; k++)
            if (!strcmp(lists[i].bindings[k].function, function))
                return name_of_binding(&lists[i].bindings[k]);
    return "?";
}

static void taken_text(int row, char *text, size_t size)
{
    if (row == ROW_HEADING)
        SDL_snprintf(text, size, "%s: %s", word(WORD_TAKEN), name_of_function(taken.by));
    else
        SDL_strlcpy(text, word(row == ROW_FIRST ? WORD_TAKE_ANYWAY : WORD_CANCEL), size);
}

static void row_text(int row, char *text, size_t size)
{
    const binding_t *bindings;
    int count = bindings_of_page(&bindings);
    if (page == PAGE_TAKEN) {
        taken_text(row, text, size);
        return;
    }
    if (is_question()) {
        SDL_strlcpy(text, word((page == PAGE_ASK ? WORD_ASK_APPLY : WORD_QUESTION) + row), size);
        return;
    }
    if (has_items()) {
        item_text(row < shown_count ? shown[row] : ITEM_BACK, text, size);
        shorten(text);
        return;
    }
    if (row >= count) {
        SDL_strlcpy(text, word(row == row_count() - 1 ? WORD_BACK : WORD_RESET), size);
        return;
    }
    const char *name = name_of_binding(&bindings[row]);
    if (row == waiting && !chosen)
        SDL_snprintf(text, size, "%s: %s", name, word(page == PAGE_KEYBOARD ? WORD_PRESS_KEY : WORD_PRESS_BUTTON));
    else if (page == PAGE_KEYBOARD) {
        char key[40];
        SDL_strlcpy(key, controls_key_name(bindings[row].function), sizeof key);
        const char *usual = controls_usual_key_name(bindings[row].function);
        SDL_snprintf(text, size, usual ? "%s: %s (%s)" : "%s: %s", name, key, usual);
    }
    else
        SDL_strlcpy(text, name, size);
}

static uint32_t arrow_object(uint32_t menu, const char *kind, int number)
{
    char name[24];
    SDL_snprintf(name, sizeof name, "%s%02d", kind, number);
    return child_of(menu, name);
}

static void show_arrows(uint32_t menu, int number, bool wanted)
{
    static const char *const kinds[] = {LESS, MORE};
    for (int i = 0; i < 2; i++) {
        uint32_t arrow = arrow_object(menu, kinds[i], number);
        if (!arrow || view_active(arrow) == wanted)
            continue;
        engine_set_active(arrow, wanted);
        just_opened |= wanted;
    }
}

static void show_rows(uint32_t menu)
{
    char text[160];
    draft_show(is_drafted());
    find_shown();
    for (int i = 0; i < ROWS; i++) {
        uint32_t row = row_object(menu, i);
        if (!row)
            continue;
        bool there = page != PAGE_CLOSED && i < row_count();
        if (there) {
            row_text(i, text, sizeof text);
            engine_set_text(row, text);
            letters[i] = (int)SDL_utf8strlen(text);
        }
        show_arrows(menu, i, there && !pad_state.in_use && has_items() && i < shown_count && is_number(shown[i]));
        if (view_active(row) != there) {
            engine_set_active(row, there);
            just_opened |= there;
        }
    }
    draft_show(false);
}

static bool game_waits(uint32_t menu)
{
    uint32_t resume = child_of(menu, "ResumeGame");
    return resume && view_enabled(resume);
}

static void show_menu_entries(uint32_t menu, bool visible)
{
    static const char *const entries[] = {"NewGame", "LoadGame", "Credits", "ResumeGame", "Quit", ENTRY, SAVE_ENTRY};
    for (size_t i = 0; i < SDL_arraysize(entries); i++) {
        uint32_t entry = child_of(menu, entries[i]);
        if (entry)
            engine_set_active(entry, visible);
    }
}

static uint32_t add_part(uint32_t menu, uint32_t pattern, const char *name, const char *command)
{
    uint32_t part = engine_copy(pattern, menu);
    if (!part)
        return 0;
    engine_set_name(part, name);
    engine_set_click(part, command);
    return part;
}

static void add_arrow(uint32_t menu, uint32_t pattern, const char *kind, const char *order, const char *text, int number)
{
    char name[24], command[40];
    SDL_snprintf(name, sizeof name, "%s%02d", kind, number);
    SDL_snprintf(command, sizeof command, "recomp settings %s %d", order, number);
    uint32_t arrow = add_part(menu, pattern, name, command);
    if (!arrow)
        return;
    engine_set_text(arrow, text);
    engine_set_active(arrow, false);
}

static void build(uint32_t menu)
{
    uint32_t pattern = child_of(menu, "Credits");
    char name[24], command[32];
    if (!pattern)
        return;
    uint32_t entry = add_part(menu, pattern, ENTRY, "recomp settings open");
    if (!entry)
        return;
    engine_set_text(entry, word_of_game("OPTIONS", "Options"));
    engine_set_active(entry, true);
    uint32_t save = add_part(menu, pattern, SAVE_ENTRY, "recomp settings save");
    if (save) {
        engine_set_text(save, word_of_game("SAVE", "Save"));
        engine_set_active(save, false);
    }
    for (int i = 0; i < ROWS; i++) {
        SDL_snprintf(name, sizeof name, ROW_NAME, i);
        SDL_snprintf(command, sizeof command, "recomp settings row %d", i);
        uint32_t row = add_part(menu, pattern, name, command);
        if (row)
            engine_set_active(row, false);
        add_arrow(menu, pattern, LESS, "less", "<", i);
        add_arrow(menu, pattern, MORE, "more", ">", i);
    }
    log_line("settings: entry added to the menu");
}

static void place(uint32_t part, float x, float y, float width, float height)
{
    if (just_opened)
        view_place_part(part, x, y, width, height);
    else
        view_place_if_needed(part, x, y, width, height);
}

static float row_height(void)
{
    return SDL_min(ROW_HEIGHT, ROWS_HEIGHT / (float)row_count());
}

static int line_of(int row)
{
    return !is_question() ? row : row == ROW_HEADING ? QUESTION_LINE : QUESTION_LINE + 1 + row;
}

static void move_picture(uint32_t menu, float wanted)
{
    static float aside;
    static Uint64 before;
    uint32_t picture = child_of(menu, "Background");
    Uint64 now = SDL_GetTicks();
    float passed = SDL_min((float)(now - before) / 1000.0f, 0.1f);
    before = now;
    aside += (wanted - aside) * SDL_min(passed * ASIDE_SPEED, 1.0f);
    if (SDL_fabsf(wanted - aside) < 1.0f)
        aside = wanted;
    if (picture)
        view_push_left(picture, aside);
}

static int most_letters(void)
{
    int most = 0;
    for (int i = 0; has_items() && i < shown_count; i++)
        if (is_number(shown[i]))
            most = SDL_max(most, letters[i]);
    return most;
}

static void place_parts(uint32_t menu)
{
    static const char *const below[] = {SAVE_ENTRY, ENTRY, "Credits", "ResumeGame", "Quit"};
    static float usual[SDL_arraysize(below)];
    static int settling;
    uint32_t above = child_of(menu, "LoadGame"), first = child_of(menu, "NewGame"), save = child_of(menu, SAVE_ENTRY);
    float shift = view_menu_shift(), wider = is_question() ? QUESTION_WIDER : 0.0f;
    bool waits = game_waits(menu);
    if (save && page == PAGE_CLOSED && view_active(save) != (waits && saving_possible())) {
        engine_set_active(save, waits && saving_possible());
        settling = SETTLING;
    }
    just_opened |= settling > 0;
    settling -= settling > 0;
    if (above && first) {
        rect_t load = view_local_rect(above), start = view_local_rect(first);
        for (size_t i = 0; i < SDL_arraysize(below); i++) {
            uint32_t entry = child_of(menu, below[i]);
            float even = load.y + (load.y - start.y) * (float)(i + 1);
            if (!entry)
                continue;
            if (usual[i] == 0.0f)
                usual[i] = i > 1 ? view_local_rect(entry).y : load.y + load.y - start.y;
            place(entry, load.x, waits ? even : usual[i], load.width, load.height);
        }
    }
    float left = ROW_LEFT + shift - SDL_max(ROWS_ASIDE - shift, 0.0f);
    move_picture(menu, page == PAGE_CLOSED ? 0.0f : SDL_max(PICTURE_ASIDE - shift, 0.0f));
    float half = (float)most_letters() * LETTER_WIDTH / 2.0f + ARROW_GAP;
    for (int i = 0; page != PAGE_CLOSED && i < ROWS; i++) {
        uint32_t row = row_object(menu, i), less = arrow_object(menu, LESS, i), more = arrow_object(menu, MORE, i);
        float y = ROW_TOP + (float)line_of(i) * row_height(), middle = left + ROW_WIDTH / 2.0f;
        if (row)
            place(row, left - wider, y, ROW_WIDTH + wider * 2.0f, row_height());
        if (less && view_active(less))
            place(less, middle + half, y, ARROW_WIDTH, row_height());
        if (more && view_active(more))
            place(more, middle + half + ARROW_WIDTH, y, ARROW_WIDTH, row_height());
    }
    just_opened = false;
}

static void open_page(page_t wanted);

static bool should_ask(void)
{
    bool player = !options.seconds || options.first_start;
    return !asked && !settings.controls_chosen && player && !options.load && page == PAGE_CLOSED;
}

void settings_menu_update(void)
{
    uint32_t menu = options.original ? 0 : find_menu();
    if (!menu || !view_is_started(menu)) {
        if (menu && page != PAGE_CLOSED) {
            page = PAGE_CLOSED;
            waiting = -1;
            show_rows(menu);
            show_menu_entries(menu, true);
        }
        return;
    }
    if (!child_of(menu, ENTRY)) {
        build(menu);
        just_opened = true;
    }
    if (should_ask()) {
        asked = true;
        open_page(PAGE_QUESTION);
        focus_choose(packs_count() ? ROW "03" : ROW "02");
    }
    place_parts(menu);
    if (saved_at && film_ticks() - saved_at > SAID) {
        saved_at = 0;
        engine_set_text(child_of(menu, SAVE_ENTRY), word_of_game("SAVE", "Save"));
    }
    if (applied_at && SDL_GetTicks() - applied_at > SAID) {
        applied_at = 0;
        show_rows(menu);
    }
    if (page != PAGE_CLOSED && draft_follow())
        show_rows(menu);
    if (waiting >= 0 && film_ticks() - waiting_since > CAPTURE_TIME) {
        waiting = -1;
        show_rows(menu);
    }
}

void settings_menu_wake(void)
{
    uint32_t menu = options.original ? 0 : find_menu();
    if (!menu || !child_of(menu, ENTRY))
        return;
    show_menu_entries(menu, true);
    for (int i = 0; i < ROWS; i++)
        if (row_object(menu, i))
            engine_set_active(row_object(menu, i), true);
}

void settings_menu_rest(void)
{
    uint32_t menu = options.original ? 0 : find_menu();
    if (!menu || !child_of(menu, ENTRY))
        return;
    show_menu_entries(menu, page == PAGE_CLOSED);
    show_rows(menu);
}

bool settings_menu_open(void)
{
    return page != PAGE_CLOSED;
}

bool settings_menu_waits(void)
{
    return waiting >= 0;
}

static void open_page(page_t wanted)
{
    uint32_t menu = find_menu();
    if (page == PAGE_CLOSED)
        show_menu_entries(menu, false);
    page = wanted;
    just_opened = true;
    waiting = -1;
    if (page == PAGE_CLOSED)
        show_menu_entries(menu, true);
    show_rows(menu);
    place_parts(menu);
    prompts_clear();
}

static void leave(page_t to, item_t from)
{
    open_page(to);
    focus_choose(row_name(from));
}

static void answer_taken(int row)
{
    char name[24];
    if (row == ROW_HEADING)
        return;
    if (row == ROW_FIRST)
        controls_change(pad_extra[taken.row].function, SDL_SCANCODE_UNKNOWN, taken.input);
    open_page(PAGE_PAD_EXTRA);
    SDL_snprintf(name, sizeof name, ROW_NAME, taken.row);
    focus_choose(name);
}

static void answer(int row)
{
    item_t from = asked_from == PAGE_DISPLAY ? ITEM_DISPLAY : ITEM_GRAPHICS;
    if (row == ROW_HEADING)
        return;
    if (row == ROW_FIRST)
        draft_apply();
    else
        draft_drop();
    leave(PAGE_MAIN, from);
}

void settings_menu_back(void)
{
    page_t from = page;
    if (from == PAGE_CLOSED)
        return;
    if (from == PAGE_ASK) {
        answer(ROW_SECOND);
        return;
    }
    if (from == PAGE_TAKEN) {
        answer_taken(ROW_SECOND);
        return;
    }
    for (size_t i = 0; i < SDL_arraysize(branches); i++) {
        if (branches[i].page != from)
            continue;
        if (is_drafted() && branches[i].above == PAGE_MAIN && draft_is_changed()) {
            asked_from = from;
            open_page(PAGE_ASK);
            focus_choose(ROW "01");
            return;
        }
        applied_at = 0;
        leave(branches[i].above, branches[i].item);
        return;
    }
    open_page(PAGE_CLOSED);
    if (from != PAGE_QUESTION)
        focus_choose(ENTRY);
}

static int stepped(int value, int step, int lowest, bool around)
{
    value += step;
    if (value > SETTING_STEPS)
        return around ? lowest : SETTING_STEPS;
    return SDL_max(value, lowest);
}

static void change_item(item_t item, int step, bool around)
{
    bool drafted = is_drafted();
    draft_show(drafted);
    if (is_scene(item))
        settings_next_look((scene_look_t)(item - ITEM_SCENE), step);
    else switch (item) {
    case ITEM_LANGUAGE:
        if (words_next_language(step)) {
            engine_load_texts(WORDS_FILE);
            engine_translate_views();
            quest_log_name();
        }
        break;
    case ITEM_AUTOSAVE:
        settings.autosave = !settings.autosave;
        break;
    case ITEM_CLASSIC:
        settings.classic = !settings.classic;
        break;
    case ITEM_SPEED:
        settings.camera_speed = stepped(settings.camera_speed, step, 1, around);
        break;
    case ITEM_MOUSE_SPEED:
        settings.mouse_speed = stepped(settings.mouse_speed, step, 1, around);
        break;
    case ITEM_SWIPE_SPEED:
        settings.swipe_speed = stepped(settings.swipe_speed, step, 1, around);
        break;
    case ITEM_INVERT:
        settings.invert_camera = !settings.invert_camera;
        break;
    case ITEM_STICKS:
        settings.swap_sticks = !settings.swap_sticks;
        break;
    case ITEM_DEAD_ZONE:
        settings.dead_zone = (settings.dead_zone + step + DEAD_ZONES) % DEAD_ZONES;
        break;
    case ITEM_VIBRATION:
        gamepad_vibration = !gamepad_vibration;
        gamepad_vibrate(0.5f, 0.5f, 200);
        break;
    case ITEM_LOOK:
        settings.look = (settings.look + step + LOOKS) % LOOKS;
        break;
    case ITEM_COLOR:
        settings.white_buttons = !settings.white_buttons;
        prompts_forget();
        break;
    case ITEM_STYLE:
        settings_next_style(step, packs_first(), effects_possible());
        break;
    case ITEM_STRENGTH:
        settings_next_strength(step);
        break;
    case ITEM_TEXTURES:
        packs_choose(step);
        break;
    case ITEM_QUALITY:
        settings.quality = (settings.quality + step + SETTING_QUALITIES) % SETTING_QUALITIES;
        settings.resolution = settings.sharpness = 0;
        settings.edges = EDGES_AUTOMATIC;
        break;
    case ITEM_RESOLUTION:
        settings.resolution = (settings.resolution + step + SETTING_RESOLUTIONS) % SETTING_RESOLUTIONS;
        break;
    case ITEM_EDGES:
        settings.edges = (settings.edges + step + SETTING_EDGES) % SETTING_EDGES;
        break;
    case ITEM_SCREEN:
        change_screen(step);
        break;
    case ITEM_SHAPE:
        settings.old_shape = !settings.old_shape;
        break;
    case ITEM_DOCK:
        settings.dock_at_edge = !settings.dock_at_edge;
        break;
    case ITEM_RATE:
        settings.rate = (settings.rate + step + SETTING_RATES) % SETTING_RATES;
        break;
    case ITEM_SHOW_RATE:
        settings.hud = (settings.hud + step + SETTING_HUDS) % SETTING_HUDS;
        break;
    case ITEM_FILTER:
        settings.filter = (settings.filter + step + FILTERS) % FILTERS;
        break;
    case ITEM_FILTER_STRENGTH:
        settings.filter_strength = (settings.filter_strength + step + FILTER_STRENGTHS) % FILTER_STRENGTHS;
        break;
    case ITEM_RAIN:
        settings.rain = (settings.rain + step + RAINS) % RAINS;
        break;
    case ITEM_TRIAL:
        trial_ask();
        break;
    case ITEM_RESET:
        settings_reset_group(group_of_page());
        break;
    case ITEM_BAR:
        settings.modern_bar = !settings.modern_bar;
        break;
    case ITEM_BAR_HIDES:
        settings.hide_bar = !settings.hide_bar;
        break;
    case ITEM_BUBBLES:
        settings.plain_letters = !settings.plain_letters;
        break;
    case ITEM_HINTS:
        settings_switch_hints();
        break;
    case ITEM_LARGER_TEXTS:
        settings.large_text = (settings.large_text + step + LARGE_TEXTS) % LARGE_TEXTS;
        break;
    case ITEM_MUSIC:
        settings.music = stepped(settings.music, step, 0, around);
        sound_settings_changed();
        break;
    case ITEM_EFFECTS:
        settings.effects = stepped(settings.effects, step, 0, around);
        sound_settings_changed();
        sound_try_effects();
        break;
    default:
        break;
    }
    draft_show(false);
    if (drafted)
        applied_at = 0;
    else
        controls_save();
    show_rows(find_menu());
}

static void apply(void)
{
    draft_apply();
    applied_at = SDL_GetTicks();
    show_rows(find_menu());
}

static bool open_branch(item_t item)
{
    for (size_t i = 0; i < SDL_arraysize(branches); i++) {
        if (branches[i].item != item)
            continue;
        if (branches[i].above == PAGE_MAIN)
            draft_open();
        applied_at = 0;
        open_page(branches[i].page);
        focus_choose(ROW "00");
        return true;
    }
    return false;
}

static void choose_way(play_way_t way)
{
    draft_open();
    draft_show(true);
    settings_use_way(way, packs_first());
    draft_show(false);
    settings.controls_chosen = true;
    draft_apply();
    controls_save();
    open_page(PAGE_CLOSED);
    focus_choose("NewGame");
}

static void choose_row(int row)
{
    if (page == PAGE_QUESTION) {
        if (row != ROW_HEADING)
            choose_way((play_way_t)(row - ROW_FIRST));
        return;
    }
    if (page == PAGE_ASK) {
        answer(row);
        return;
    }
    if (page == PAGE_TAKEN) {
        answer_taken(row);
        return;
    }
    const binding_t *bindings;
    if (row == row_count() - 1)
        settings_menu_back();
    else if (!has_items() && row >= bindings_of_page(&bindings)) {
        if (page == PAGE_PAD_EXTRA)
            controls_make_extras_usual();
        else
            controls_make_usual(is_pad_page());
        show_rows(find_menu());
    }
    else if (has_items()) {
        if (shown[row] == ITEM_APPLY)
            apply();
        else if (!open_branch(shown[row]))
            change_item(shown[row], 1, true);
    }
    else {
        waiting = row;
        waiting_since = film_ticks();
        released = chosen = false;
        show_rows(find_menu());
    }
}

void settings_menu_command(const char *command)
{
    int row;
    if (!strcmp(command, "open")) {
        open_page(PAGE_MAIN);
    } else if (!strcmp(command, "save")) {
        uint32_t entry = child_of(find_menu(), SAVE_ENTRY);
        if (entry && saving_now()) {
            engine_set_text(entry, word(WORD_SAVED));
            saved_at = film_ticks();
        }
    }
    else if (page != PAGE_CLOSED && SDL_sscanf(command, "row %d", &row) == 1)
        choose_row(row);
    else if (has_items() && SDL_sscanf(command, "less %d", &row) == 1 && row < shown_count)
        change_item(shown[row], -1, true);
    else if (has_items() && SDL_sscanf(command, "more %d", &row) == 1 && row < shown_count)
        change_item(shown[row], 1, true);
}

static int row_number(const char *name)
{
    return strncmp(name, ROW, strlen(ROW)) ? -1 : SDL_atoi(name + strlen(ROW));
}

bool settings_menu_is_fixed(const char *name)
{
    return (is_question() && row_number(name) == ROW_HEADING) || !strncmp(name, LESS, strlen(LESS)) || !strncmp(name, MORE, strlen(MORE));
}

bool settings_menu_has_value(const char *name)
{
    int row = row_number(name);
    return row >= 0 && has_items() && row < shown_count && shown[row] >= ITEM_LANGUAGE;
}

bool settings_menu_change(const char *name, int step)
{
    int row = row_number(name);
    if (!settings_menu_has_value(name))
        return false;
    change_item(shown[row], step, false);
    return true;
}

const char *settings_menu_button(const char *name)
{
    const binding_t *bindings;
    int row = row_number(name), count = bindings_of_page(&bindings);
    return is_pad_page() && row >= 0 && row < count && (row != waiting || chosen)
               ? controls_button_name(bindings[row].function) : NULL;
}

const char *settings_menu_last_row(void)
{
    static char name[24];
    if (page == PAGE_CLOSED || is_question())
        return NULL;
    SDL_snprintf(name, sizeof name, ROW_NAME, row_count() - 1);
    return name;
}

void settings_menu_capture(const bool *pressed)
{
    const binding_t *bindings;
    SDL_Scancode key = SDL_SCANCODE_UNKNOWN;
    gamepad_update();
    int input = gamepad_pressed_input(), row = waiting;
    for (int i = 1; !key && i < SDL_SCANCODE_COUNT; i++)
        if (pressed[i])
            key = (SDL_Scancode)i;
    if (chosen && !key && !input) {
        waiting = -1;
        if (taken.by && page == PAGE_PAD_EXTRA) {
            open_page(PAGE_TAKEN);
            focus_choose(ROW "01");
        }
        return;
    }
    if (!released || chosen) {
        released |= !key && !input;
        return;
    }
    bindings_of_page(&bindings);
    bool wants_key = page == PAGE_KEYBOARD, is_menu = !strcmp(bindings[row].function, "menu");
    if (!key && !input)
        return;
    taken.by = NULL;
    if (page == PAGE_PAD_EXTRA && input && input != gamepad_input(controls_button_name(bindings[row].function)))
        taken.by = controls_taken_by(bindings[row].function, input);
    taken.row = row;
    taken.input = input;
    if (!taken.by && wants_key && key && (key != SDL_SCANCODE_ESCAPE || is_menu))
        controls_change(bindings[row].function, key, 0);
    else if (!taken.by && !wants_key && input && (is_menu || input != gamepad_input(controls_input(CONTROL_MENU))))
        controls_change(bindings[row].function, SDL_SCANCODE_UNKNOWN, input);
    chosen = true;
    show_rows(find_menu());
}
