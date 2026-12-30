#include "settings_menu.h"

#include <SDL3/SDL.h>
#include <string.h>
#include <windows.h>

#include "controls.h"
#include "display.h"
#include "dock.h"
#include "draft.h"
#include "engine.h"
#include "engine_info.h"
#include "focus.h"
#include "gamepad.h"
#include "log.h"
#include "looks.h"
#include "native32.h"
#include "options.h"
#include "prompts.h"
#include "quality.h"
#include "quest_log.h"
#include "saving.h"
#include "settings.h"
#include "packs.h"
#include "sound.h"
#include "view.h"
#include "words.h"

#define ROWS 15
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
#define READY 400
#define SETTLING 5
#define QUESTION_LINE 2
#define QUESTION_WIDER 32.0f
#define LONGEST_ROW 28

typedef enum { PAGE_CLOSED, PAGE_MAIN, PAGE_GRAPHICS, PAGE_EACH, PAGE_DISPLAY, PAGE_SOUND, PAGE_CONTROLS, PAGE_KEYBOARD, PAGE_CONTROLLER, PAGE_GAME, PAGE_QUESTION, PAGE_ASK, PAGES } page_t;
typedef enum { ITEM_BACK, ITEM_APPLY, ITEM_RESET, ITEM_GRAPHICS, ITEM_EACH, ITEM_DISPLAY, ITEM_SOUND, ITEM_CONTROLS, ITEM_KEYBOARD, ITEM_CONTROLLER, ITEM_GAME,
               ITEM_LANGUAGE, ITEM_AUTOSAVE, ITEM_BAR, ITEM_CLASSIC, ITEM_SPEED, ITEM_MOUSE_SPEED, ITEM_SWIPE_SPEED, ITEM_INVERT, ITEM_STICKS, ITEM_VIBRATION, ITEM_LOOK, ITEM_COLOR,
               ITEM_STYLE, ITEM_STRENGTH, ITEM_TEXTURES, ITEM_QUALITY, ITEM_RESOLUTION, ITEM_EDGES, ITEM_SCREEN, ITEM_SHAPE, ITEM_DOCK, ITEM_RATE, ITEM_SHOW_RATE,
               ITEM_MUSIC, ITEM_EFFECTS, ITEM_SCENE, ITEM_SCENE_END = ITEM_SCENE + SCENE_LOOKS } item_t;
typedef enum { ROW_HEADING, ROW_FIRST, ROW_SECOND, QUESTION_ROWS } question_row_t;

typedef struct {
    const char *function;
    word_t word;
    const char *game_word;
} binding_t;

static const item_t rows[PAGES][ROWS] = {
    [PAGE_MAIN] = {ITEM_GRAPHICS, ITEM_DISPLAY, ITEM_SOUND, ITEM_CONTROLS, ITEM_GAME},
    [PAGE_GRAPHICS] = {ITEM_STYLE, ITEM_STRENGTH, ITEM_TEXTURES, ITEM_QUALITY, ITEM_RESOLUTION, ITEM_EDGES, ITEM_EACH, ITEM_RESET, ITEM_APPLY},
    [PAGE_EACH] = {ITEM_SCENE + SCENE_SHADOWS, ITEM_SCENE + SCENE_TRACED, ITEM_SCENE + SCENE_LIGHT, ITEM_SCENE + SCENE_GLOW, ITEM_SCENE + SCENE_LAMPS, ITEM_SCENE + SCENE_MOOD,
                   ITEM_SCENE + SCENE_GRASS, ITEM_SCENE + SCENE_DETAIL, ITEM_SCENE + SCENE_TREES, ITEM_SCENE + SCENE_WATER, ITEM_SCENE + SCENE_SEASON, ITEM_APPLY},
    [PAGE_DISPLAY] = {ITEM_SCREEN, ITEM_SHAPE, ITEM_DOCK, ITEM_RATE, ITEM_SHOW_RATE, ITEM_RESET, ITEM_APPLY},
    [PAGE_SOUND] = {ITEM_MUSIC, ITEM_EFFECTS},
    [PAGE_CONTROLS] = {ITEM_CLASSIC, ITEM_SPEED, ITEM_MOUSE_SPEED, ITEM_SWIPE_SPEED, ITEM_INVERT, ITEM_STICKS, ITEM_VIBRATION, ITEM_LOOK, ITEM_COLOR, ITEM_KEYBOARD, ITEM_CONTROLLER},
    [PAGE_GAME] = {ITEM_LANGUAGE, ITEM_AUTOSAVE, ITEM_BAR},
};
static const struct {
    page_t page, above;
    item_t item;
} branches[] = {
    {PAGE_GRAPHICS, PAGE_MAIN, ITEM_GRAPHICS}, {PAGE_EACH, PAGE_GRAPHICS, ITEM_EACH}, {PAGE_DISPLAY, PAGE_MAIN, ITEM_DISPLAY}, {PAGE_SOUND, PAGE_MAIN, ITEM_SOUND},
    {PAGE_CONTROLS, PAGE_MAIN, ITEM_CONTROLS}, {PAGE_KEYBOARD, PAGE_CONTROLS, ITEM_KEYBOARD}, {PAGE_CONTROLLER, PAGE_CONTROLS, ITEM_CONTROLLER}, {PAGE_GAME, PAGE_MAIN, ITEM_GAME},
};
static const binding_t keyboard[] = {
    {"forward", WORD_FORWARD, NULL}, {"back", WORD_BACKWARD, NULL}, {"left", WORD_LEFT, NULL},
    {"right", WORD_RIGHT, NULL},     {"jump", WORD_JUMP, NULL},     {"brake", WORD_STOP, NULL},
    {"sprint", WORD_SPRINT, NULL},   {"menu", WORDS, "MAIN_MENU"},  {"map", WORDS, "MAP"},
};
static const binding_t controller[] = {
    {"click", WORD_USE, NULL},       {"cancel", WORD_CLOSE, NULL},      {"jump", WORD_JUMP, NULL},
    {"faster", WORD_FASTER, NULL},   {"slower", WORD_SLOWER, NULL},     {"brake", WORD_REAR, NULL},
    {"sprint", WORD_SPRINT, NULL},   {"menu", WORDS, "MAIN_MENU"},
    {"map", WORDS, "MAP"},           {"windows", WORD_WINDOWS, NULL},   {"previous", WORD_PREVIOUS, NULL},
    {"next", WORD_NEXT, NULL},       {"behind", WORD_BEHIND, NULL},     {"wheel", WORD_WHEEL, NULL},
};

static page_t page, asked_from;
static item_t shown[ROWS];
static int shown_count;
static Uint64 applied_at;
static bool just_opened;
static bool asked;
static int waiting = -1;
static bool released;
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
    *bindings = page == PAGE_KEYBOARD ? keyboard : controller;
    return page == PAGE_KEYBOARD ? (int)SDL_arraysize(keyboard) : (int)SDL_arraysize(controller);
}

static bool has_items(void)
{
    return page < PAGES && page != PAGE_CLOSED && rows[page][0] != ITEM_BACK;
}

static bool is_question(void)
{
    return page == PAGE_QUESTION || page == PAGE_ASK;
}

static bool is_drafted(void)
{
    return page == PAGE_GRAPHICS || page == PAGE_EACH || page == PAGE_DISPLAY;
}

static group_t group_of_page(void)
{
    return page == PAGE_DISPLAY ? GROUP_DISPLAY : GROUP_GRAPHICS;
}

static bool is_offered(item_t item)
{
    style_t style = settings_style();
    switch (item) {
    case ITEM_STRENGTH:
    case ITEM_EACH: return style == STYLE_REMASTERED_PLUS;
    case ITEM_TEXTURES: return style != STYLE_ORIGINAL && packs_count();
    case ITEM_QUALITY:
    case ITEM_RESOLUTION:
    case ITEM_EDGES: return style != STYLE_ORIGINAL;
    case ITEM_DOCK:
    case ITEM_SWIPE_SPEED: return HAS_DOCK;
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
        return QUESTION_ROWS;
    return (has_items() ? shown_count : bindings_of_page(&bindings)) + 1;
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
    static const char *const names[LOOKS] = {NULL, "Xbox", "PlayStation", "Switch"};
    return settings.look == LOOK_AUTOMATIC ? word(WORD_AUTOMATIC) : names[settings.look];
}

static void rate_text(char *text, size_t size)
{
    const SDL_DisplayMode *mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
    if (settings.rate == RATE_MONITOR && mode && mode->refresh_rate > 1.0f)
        SDL_snprintf(text, size, "%s: %s (%d)", word(WORD_RATE), word(WORD_MONITOR), (int)(mode->refresh_rate + 0.5f));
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

static void strength_text(word_t name, int strength, char *text, size_t size)
{
    if (strength)
        SDL_snprintf(text, size, "%s: %d %%", word(name), strength * 100 / SETTING_STEPS);
    else
        SDL_snprintf(text, size, "%s: %s", word(name), word(WORD_OFF));
}

static const char *style_name(void)
{
    static const char *const names[STYLES] = {NULL, "Original+", "Remastered", "Remastered+"};
    style_t style = settings_style();
    return names[style] ? names[style] : "Original";
}

static const char *strength_name(void)
{
    static const word_t names[STRENGTHS + 1] = {WORD_LIGHTLY, WORD_MEDIUM, WORD_HIGH, WORD_OWN};
    return word(names[settings_strength()]);
}

static const char *screen_name(void)
{
    if (!settings.fullscreen)
        return word(WORD_WINDOW);
    return word(!HAS_DOCK ? WORD_FULLSCREEN : settings.half_fullscreen ? WORD_HALF : WORD_WHOLE);
}

static void change_screen(int step)
{
    int count = HAS_DOCK ? 3 : 2, now = !settings.fullscreen ? 0 : settings.half_fullscreen ? 1 : count - 1;
    now = (now + step + count) % count;
    settings.fullscreen = now != 0;
    if (HAS_DOCK && now)
        settings.half_fullscreen = now == 1;
}

static bool is_scene(item_t item)
{
    return item >= ITEM_SCENE && item < ITEM_SCENE_END;
}

static void item_text(item_t item, char *text, size_t size)
{
    static const word_t scene[SCENE_LOOKS] = {WORD_SHADOWS, WORD_TRACED, WORD_LIGHT, WORD_GLOW, WORD_LAMPS, WORD_SEASON_COLORS, WORD_GRASS, WORD_SURFACES, WORD_TREES, WORD_WATER, WORD_SEASON_EFFECTS};
    if (is_scene(item)) {
        strength_text(scene[item - ITEM_SCENE], settings.scene[item - ITEM_SCENE], text, size);
        return;
    }
    switch (item) {
    case ITEM_APPLY: SDL_strlcpy(text, word(applied_at ? WORD_APPLIED : WORD_APPLY), size); break;
    case ITEM_RESET: SDL_strlcpy(text, word(WORD_RESET), size); break;
    case ITEM_GRAPHICS: SDL_strlcpy(text, word(WORD_GRAPHICS), size); break;
    case ITEM_EACH: SDL_strlcpy(text, word(WORD_EACH), size); break;
    case ITEM_DISPLAY: SDL_strlcpy(text, word(WORD_DISPLAY), size); break;
    case ITEM_SOUND: SDL_strlcpy(text, word(WORD_SOUND), size); break;
    case ITEM_CONTROLS: SDL_strlcpy(text, word(WORD_CONTROLS), size); break;
    case ITEM_KEYBOARD: SDL_strlcpy(text, word(WORD_KEYBOARD), size); break;
    case ITEM_CONTROLLER: SDL_strlcpy(text, word(WORD_CONTROLLER), size); break;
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
    case ITEM_VIBRATION: SDL_snprintf(text, size, "%s: %s", word(WORD_VIBRATION), on_off(gamepad_vibration)); break;
    case ITEM_LOOK: SDL_snprintf(text, size, "%s: %s", word(WORD_BUTTON_LOOK), look_name()); break;
    case ITEM_COLOR: SDL_snprintf(text, size, "%s: %s", word(WORD_BUTTON_COLOR), word(settings.white_buttons ? WORD_WHITE : WORD_COLORED)); break;
    case ITEM_STYLE: SDL_snprintf(text, size, "%s: %s", word(WORD_STYLE), style_name()); break;
    case ITEM_STRENGTH: SDL_snprintf(text, size, "%s: %s", word(WORD_STRENGTH), strength_name()); break;
    case ITEM_TEXTURES: SDL_snprintf(text, size, "%s: %s", word(WORD_TEXTURES), settings.pack[0] ? settings.pack : word(WORD_ORIGINAL)); break;
    case ITEM_QUALITY: quality_text(text, size); break;
    case ITEM_RESOLUTION: SDL_snprintf(text, size, settings.resolution ? "%s: %s %%" : "%s: %s", word(WORD_RESOLUTION), settings.resolution ? settings_resolutions[settings.resolution] : word(WORD_AUTOMATIC)); break;
    case ITEM_EDGES: SDL_snprintf(text, size, settings.edges == EDGES_AUTOMATIC ? "%s: %s (%s)" : "%s: %s", word(WORD_EDGES), settings.edges == EDGES_AUTOMATIC ? word(WORD_AUTOMATIC) : edges_name(settings.edges), edges_name((int)quality_level())); break;
    case ITEM_SCREEN: SDL_snprintf(text, size, "%s: %s", word(WORD_MODE), screen_name()); break;
    case ITEM_SHAPE: SDL_snprintf(text, size, settings.old_shape ? "%s: %s 4:3" : "%s: %s", word(WORD_SHAPE), word(settings.old_shape ? WORD_ORIGINAL : WORD_AUTOMATIC)); break;
    case ITEM_DOCK: SDL_snprintf(text, size, "%s: %s", word(WORD_DOCK), on_off(settings.dock_at_edge)); break;
    case ITEM_RATE: rate_text(text, size); break;
    case ITEM_SHOW_RATE: SDL_snprintf(text, size, "%s: %s", word(WORD_SHOW_RATE), settings.hud == HUD_FPS ? "FPS" : word(settings.hud ? WORD_DETAILS : WORD_OFF)); break;
    case ITEM_MUSIC: SDL_snprintf(text, size, "%s: %d", word_of_game("MUSIC_VOLUME", "Music Volume"), settings.music); break;
    case ITEM_EFFECTS: SDL_snprintf(text, size, "%s: %d", word_of_game("EFFECT_VOLUME", "Effects Volume"), settings.effects); break;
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

static void row_text(int row, char *text, size_t size)
{
    const binding_t *bindings;
    int count = bindings_of_page(&bindings);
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
        SDL_strlcpy(text, word(WORD_BACK), size);
        return;
    }
    const char *name = bindings[row].game_word ? word_of_game(bindings[row].game_word, "?") : word(bindings[row].word);
    if (row == waiting)
        SDL_snprintf(text, size, "%s: %s", name, word(page == PAGE_KEYBOARD ? WORD_PRESS_KEY : WORD_PRESS_BUTTON));
    else if (page == PAGE_KEYBOARD)
        SDL_snprintf(text, size, "%s: %s", name, controls_key_name(bindings[row].function));
    else
        SDL_strlcpy(text, name, size);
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
        }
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

static void show_menu_entries(uint32_t menu, bool shown)
{
    static const char *const entries[] = {"NewGame", "LoadGame", "Credits", "ResumeGame", "Quit", ENTRY, SAVE_ENTRY};
    for (size_t i = 0; i < SDL_arraysize(entries); i++) {
        uint32_t entry = child_of(menu, entries[i]);
        if (entry)
            engine_set_active(entry, shown);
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
    for (int i = 0; page != PAGE_CLOSED && i < ROWS; i++) {
        uint32_t row = row_object(menu, i);
        if (row)
            place(row, ROW_LEFT + shift - wider, ROW_TOP + (float)line_of(i) * row_height(), ROW_WIDTH + wider * 2.0f,
                  row_height());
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
    static DWORD started;
    uint32_t menu = options.original ? 0 : find_menu();
    if (!menu || !view_is_started(menu)) {
        started = 0;
        if (menu && page != PAGE_CLOSED) {
            page = PAGE_CLOSED;
            waiting = -1;
            show_rows(menu);
            show_menu_entries(menu, true);
        }
        return;
    }
    if (!started)
        started = GetTickCount();
    if (GetTickCount() - started < READY)
        return;
    if (!child_of(menu, ENTRY))
        build(menu);
    if (should_ask()) {
        asked = true;
        open_page(PAGE_QUESTION);
        focus_choose(ROW "01");
    }
    place_parts(menu);
    if (saved_at && GetTickCount() - saved_at > SAID) {
        saved_at = 0;
        engine_set_text(child_of(menu, SAVE_ENTRY), word_of_game("SAVE", "Save"));
    }
    if (applied_at && SDL_GetTicks() - applied_at > SAID) {
        applied_at = 0;
        show_rows(menu);
    }
    if (page != PAGE_CLOSED && draft_follow())
        show_rows(menu);
    if (waiting >= 0 && GetTickCount() - waiting_since > CAPTURE_TIME) {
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
}

static void leave(page_t to, item_t from)
{
    open_page(to);
    focus_choose(row_name(from));
}

void settings_menu_back(void)
{
    page_t from = page;
    if (from == PAGE_CLOSED)
        return;
    if (from == PAGE_ASK) {
        leave(asked_from, ITEM_APPLY);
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
        settings.scene[item - ITEM_SCENE] = stepped(settings.scene[item - ITEM_SCENE], step, 0, around);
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
        settings_next_style(step, packs_first(), looks_possible());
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
    case ITEM_RESET:
        settings_reset_group(group_of_page());
        break;
    case ITEM_BAR:
        settings.modern_bar = !settings.modern_bar;
        break;
    case ITEM_MUSIC:
        settings.music = stepped(settings.music, step, 0, around);
        sound_settings_changed();
        break;
    case ITEM_EFFECTS:
        settings.effects = stepped(settings.effects, step, 0, around);
        sound_settings_changed();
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

static void choose_controls(bool classic)
{
    settings.classic = classic;
    settings.controls_chosen = true;
    controls_save();
    open_page(PAGE_CLOSED);
    focus_choose("NewGame");
}

static void choose_row(int row)
{
    if (page == PAGE_QUESTION) {
        if (row != ROW_HEADING)
            choose_controls(row == ROW_SECOND);
        return;
    }
    if (page == PAGE_ASK) {
        answer(row);
        return;
    }
    if (row == row_count() - 1)
        settings_menu_back();
    else if (has_items()) {
        if (shown[row] == ITEM_APPLY)
            apply();
        else if (!open_branch(shown[row]))
            change_item(shown[row], 1, true);
    }
    else {
        waiting = row;
        waiting_since = GetTickCount();
        released = false;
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
            engine_set_text(entry, word_of_game("SAVING_GAME", "Saving Game"));
            saved_at = GetTickCount();
        }
    }
    else if (page != PAGE_CLOSED && SDL_sscanf(command, "row %d", &row) == 1)
        choose_row(row);
}

static int row_number(const char *name)
{
    return strncmp(name, ROW, strlen(ROW)) ? -1 : SDL_atoi(name + strlen(ROW));
}

bool settings_menu_is_heading(const char *name)
{
    return is_question() && row_number(name) == ROW_HEADING;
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
    return page == PAGE_CONTROLLER && row >= 0 && row < count && row != waiting
               ? controls_button_name(bindings[row].function) : NULL;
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
    if (!released) {
        released = !key && !input;
        return;
    }
    bindings_of_page(&bindings);
    bool wants_key = page == PAGE_KEYBOARD, is_menu = !strcmp(bindings[row].function, "menu");
    if (!key && !input)
        return;
    if (wants_key && key && (key != SDL_SCANCODE_ESCAPE || is_menu))
        controls_change(bindings[row].function, key, 0);
    else if (!wants_key && input)
        controls_change(bindings[row].function, SDL_SCANCODE_UNKNOWN, input);
    waiting = -1;
    show_rows(find_menu());
}
