#include "settings_menu.h"

#include <SDL3/SDL.h>
#include <string.h>
#include <windows.h>

#include "controls.h"
#include "display.h"
#include "engine.h"
#include "engine_info.h"
#include "focus.h"
#include "gamepad.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "settings.h"
#include "sound.h"
#include "view.h"
#include "words.h"

#define ROWS 12
#define PARTS 24
#define ENTRY "SettingsEntry"
#define ROW "SettingsRow"
#define ROW_LEFT 525.0f
#define ROW_WIDTH 430.0f
#define ROW_TOP 118.0f
#define ROW_HEIGHT 46.0f
#define CAPTURE_TIME 8000
#define READY 400
#define QUESTION_LINE 2
#define QUESTION_WIDER 32.0f

typedef enum { PAGE_CLOSED, PAGE_MAIN, PAGE_KEYBOARD, PAGE_CONTROLLER, PAGE_QUESTION } page_t;
typedef enum { ROW_CONTROLS, ROW_SPEED, ROW_INVERT, ROW_STICKS, ROW_VIBRATION, ROW_SCREEN, ROW_MUSIC, ROW_EFFECTS,
               ROW_KEYBOARD, ROW_CONTROLLER, ROW_BACK } main_row_t;
typedef enum { ROW_HEADING, ROW_MODERN, ROW_ORIGINAL, QUESTION_ROWS } question_row_t;

typedef struct {
    const char *function;
    word_t word;
    const char *game_word;
} binding_t;

static const binding_t keyboard[] = {
    {"forward", WORD_FORWARD, NULL}, {"back", WORD_BACKWARD, NULL}, {"left", WORD_LEFT, NULL},
    {"right", WORD_RIGHT, NULL},     {"jump", WORD_JUMP, NULL},     {"brake", WORD_STOP, NULL},
    {"sprint", WORD_SPRINT, NULL},   {"menu", WORDS, "MAIN_MENU"},  {"map", WORDS, "MAP"},
};
static const binding_t controller[] = {
    {"click", WORD_USE, NULL},       {"cancel", WORD_CLOSE, NULL},      {"jump", WORD_JUMP, NULL},
    {"brake", WORD_STOP, NULL},      {"sprint", WORD_SPRINT, NULL},     {"menu", WORDS, "MAIN_MENU"},
    {"map", WORDS, "MAP"},           {"windows", WORD_WINDOWS, NULL},   {"previous", WORD_PREVIOUS, NULL},
    {"next", WORD_NEXT, NULL},       {"behind", WORD_BEHIND, NULL},
};

static page_t page;
static bool asked;
static int waiting = -1;
static bool released;
static DWORD waiting_since;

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
    SDL_snprintf(name, sizeof name, ROW "%02d", number);
    return child_of(menu, name);
}

static int bindings_of_page(const binding_t **bindings)
{
    *bindings = page == PAGE_KEYBOARD ? keyboard : controller;
    return page == PAGE_KEYBOARD ? (int)SDL_arraysize(keyboard) : (int)SDL_arraysize(controller);
}

static int row_count(void)
{
    const binding_t *bindings;
    if (page == PAGE_QUESTION)
        return QUESTION_ROWS;
    return page == PAGE_MAIN ? ROW_BACK + 1 : bindings_of_page(&bindings) + 1;
}

static const char *on_off(bool on)
{
    return word(on ? WORD_ON : WORD_OFF);
}

static void main_text(int row, char *text, size_t size)
{
    switch (row) {
    case ROW_CONTROLS:
        SDL_snprintf(text, size, "%s: %s", word(WORD_CONTROLS), word(settings.classic ? WORD_ORIGINAL : WORD_MODERN));
        break;
    case ROW_SPEED:
        SDL_snprintf(text, size, "%s: %d", word(WORD_CAMERA_SPEED), settings.camera_speed);
        break;
    case ROW_INVERT:
        SDL_snprintf(text, size, "%s: %s", word(WORD_INVERT_CAMERA), on_off(settings.invert_camera));
        break;
    case ROW_STICKS:
        SDL_snprintf(text, size, "%s: %s", word(WORD_SWAP_STICKS), on_off(settings.swap_sticks));
        break;
    case ROW_VIBRATION:
        SDL_snprintf(text, size, "%s: %s", word(WORD_VIBRATION), on_off(gamepad_vibration));
        break;
    case ROW_SCREEN:
        SDL_snprintf(text, size, "%s: %s", word(WORD_FULLSCREEN), on_off(display_is_fullscreen()));
        break;
    case ROW_MUSIC:
        SDL_snprintf(text, size, "%s: %d", word_of_game("MUSIC_VOLUME", "Music Volume"), settings.music);
        break;
    case ROW_EFFECTS:
        SDL_snprintf(text, size, "%s: %d", word_of_game("EFFECT_VOLUME", "Effects Volume"), settings.effects);
        break;
    case ROW_KEYBOARD:
        SDL_strlcpy(text, word(WORD_KEYBOARD), size);
        break;
    case ROW_CONTROLLER:
        SDL_strlcpy(text, word(WORD_CONTROLLER), size);
        break;
    default:
        SDL_strlcpy(text, word(WORD_BACK), size);
        break;
    }
}

static void row_text(int row, char *text, size_t size)
{
    const binding_t *bindings;
    int count = bindings_of_page(&bindings);
    if (page == PAGE_QUESTION) {
        SDL_strlcpy(text, word(WORD_QUESTION + row), size);
        return;
    }
    if (page == PAGE_MAIN) {
        main_text(row, text, size);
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
    for (int i = 0; i < ROWS; i++) {
        uint32_t row = row_object(menu, i);
        if (!row)
            continue;
        bool shown = page != PAGE_CLOSED && i < row_count();
        if (shown) {
            row_text(i, text, sizeof text);
            engine_set_text(row, text);
        }
        if (view_active(row) != shown)
            engine_set_active(row, shown);
    }
}

static bool is_own(uint32_t part)
{
    return !strncmp(view_name(part), "Settings", 8);
}

static void show_menu_entries(uint32_t menu, bool shown)
{
    static const char *const entries[] = {"NewGame", "LoadGame", "Credits", "ResumeGame", "Quit", ENTRY};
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
    for (int i = 0; i < ROWS; i++) {
        SDL_snprintf(name, sizeof name, ROW "%02d", i);
        SDL_snprintf(command, sizeof command, "recomp settings row %d", i);
        uint32_t row = add_part(menu, pattern, name, command);
        if (row)
            engine_set_active(row, false);
    }
    log_line("settings: entry added to the menu");
}

static bool just_opened;

static void place(uint32_t part, float x, float y, float width, float height)
{
    if (just_opened)
        view_place_part(part, x, y, width, height);
    else
        view_place_if_needed(part, x, y, width, height);
}

static int line_of(int row)
{
    return page != PAGE_QUESTION ? row : row == ROW_HEADING ? QUESTION_LINE : QUESTION_LINE + 1 + row;
}

static void place_parts(uint32_t menu)
{
    uint32_t above = child_of(menu, "LoadGame"), first = child_of(menu, "NewGame"), entry = child_of(menu, ENTRY);
    float shift = view_menu_shift(), wider = page == PAGE_QUESTION ? QUESTION_WIDER : 0.0f;
    if (above && first && entry) {
        rect_t load = view_local_rect(above), start = view_local_rect(first);
        place(entry, load.x, load.y + load.y - start.y, load.width, load.height);
    }
    for (int i = 0; page != PAGE_CLOSED && i < ROWS; i++) {
        uint32_t row = row_object(menu, i);
        if (row)
            place(row, ROW_LEFT + shift - wider, ROW_TOP + (float)line_of(i) * ROW_HEIGHT, ROW_WIDTH + wider * 2.0f,
                  ROW_HEIGHT);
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

void settings_menu_back(void)
{
    page_t from = page;
    if (from == PAGE_CLOSED)
        return;
    open_page(from == PAGE_MAIN || from == PAGE_QUESTION ? PAGE_CLOSED : PAGE_MAIN);
    if (from == PAGE_QUESTION)
        return;
    focus_choose(from == PAGE_MAIN ? ENTRY : from == PAGE_KEYBOARD ? ROW "08" : ROW "09");
}

static int stepped(int value, int step, int lowest, bool around)
{
    value += step;
    if (value > SETTING_STEPS)
        return around ? lowest : SETTING_STEPS;
    return SDL_max(value, lowest);
}

static void change_main(int row, int step, bool around)
{
    switch (row) {
    case ROW_CONTROLS:
        settings.classic = !settings.classic;
        break;
    case ROW_SPEED:
        settings.camera_speed = stepped(settings.camera_speed, step, 1, around);
        break;
    case ROW_INVERT:
        settings.invert_camera = !settings.invert_camera;
        break;
    case ROW_STICKS:
        settings.swap_sticks = !settings.swap_sticks;
        break;
    case ROW_VIBRATION:
        gamepad_vibration = !gamepad_vibration;
        gamepad_vibrate(0.5f, 0.5f, 200);
        break;
    case ROW_SCREEN:
        settings.fullscreen = !display_is_fullscreen();
        display_change(settings.fullscreen);
        focus_choose(ROW "05");
        break;
    case ROW_MUSIC:
        settings.music = stepped(settings.music, step, 0, around);
        sound_settings_changed();
        break;
    case ROW_EFFECTS:
        settings.effects = stepped(settings.effects, step, 0, around);
        sound_settings_changed();
        break;
    default:
        return;
    }
    controls_save();
    show_rows(find_menu());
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
            choose_controls(row == ROW_ORIGINAL);
        return;
    }
    if (row == row_count() - 1)
        settings_menu_back();
    else if (page == PAGE_MAIN && row == ROW_KEYBOARD)
        open_page(PAGE_KEYBOARD);
    else if (page == PAGE_MAIN && row == ROW_CONTROLLER)
        open_page(PAGE_CONTROLLER);
    else if (page == PAGE_MAIN)
        change_main(row, 1, true);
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
    if (!strcmp(command, "open"))
        open_page(PAGE_MAIN);
    else if (page != PAGE_CLOSED && SDL_sscanf(command, "row %d", &row) == 1)
        choose_row(row);
}

static int row_number(const char *name)
{
    return strncmp(name, ROW, strlen(ROW)) ? -1 : SDL_atoi(name + strlen(ROW));
}

bool settings_menu_is_heading(const char *name)
{
    return page == PAGE_QUESTION && row_number(name) == ROW_HEADING;
}

bool settings_menu_has_value(const char *name)
{
    int row = row_number(name);
    return row >= 0 && page == PAGE_MAIN && row < ROW_KEYBOARD;
}

bool settings_menu_change(const char *name, int step)
{
    int row = row_number(name);
    if (!settings_menu_has_value(name))
        return false;
    change_main(row, step, false);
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
