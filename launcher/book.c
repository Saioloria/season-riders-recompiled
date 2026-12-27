#include "book.h"

#include <string.h>

#include "artwork.h"
#include "controls.h"
#include "gamepad.h"
#include "log.h"
#include "options.h"
#include "parts.h"
#include "phrases.h"
#include "preferences.h"
#include "settings.h"
#include "sharpening.h"
#include "ui.h"

#define TABS_LEFT 60.0f
#define TABS_WIDTH 280.0f
#define TITLE_TOP 48.0f
#define TITLE_SIZE 36.0f
#define TITLE_LINE 44.0f
#define TABS_TOP 110.0f
#define TAB_STEP 50.0f
#define LEFT 432.0f
#define WIDTH 784.0f
#define VIEW_TOP 94.0f
#define VIEW_HEIGHT 562.0f
#define START 14.0f
#define ROW 52.0f
#define BIND_ROW 50.0f
#define TEXT_SIZE 23.0f
#define VALUE_WIDTH 278.0f
#define ARROW 44.0f
#define BAR 108.0f
#define KEY_MIDDLE (LEFT + WIDTH - 255.0f)
#define BUTTON_MIDDLE (LEFT + WIDTH - 85.0f)
#define CELL 150.0f
#define FIRST_TAB 20
#define LEAVE 30
#define FIRST_ROW 40
#define FIRST_KEY 100
#define FIRST_BUTTON 130
#define WAIT_TIME 8.0f
#define WAIT_LEAST 0.35f

typedef enum { TAB_GENERAL, TAB_PICTURE, TAB_SOUND, TAB_CONTROLS, TAB_MODS, TAB_EXTRAS, TAB_ABOUT, TABS } tab_t;

typedef struct {
    phrase_t name;
    const char *key, *button, *shown_key, *shown_button;
} binding_t;

static const binding_t bindings[] = {
    {SAY_FORWARD, "forward", NULL, NULL, "left_stick_up"}, {SAY_BACKWARD, "back", NULL, NULL, "left_stick_down"},
    {SAY_LEFT, "left", NULL, NULL, "left_stick_left"},     {SAY_RIGHT, "right", NULL, NULL, "left_stick_right"},
    {SAY_JUMP, "jump", "jump", NULL, NULL},                {SAY_BRAKE, "brake", "brake", NULL, NULL},
    {SAY_SPRINT, "sprint", "sprint", NULL, NULL},          {SAY_MENU, "menu", "menu", NULL, NULL},
    {SAY_MAP, "map", "map", NULL, NULL},                   {SAY_USE, NULL, "click", "mouse_left", NULL},
    {SAY_CANCEL, NULL, "cancel", NULL, NULL},              {SAY_WINDOWS, NULL, "windows", NULL, NULL},
    {SAY_PREVIOUS, NULL, "previous", NULL, NULL},          {SAY_NEXT, NULL, "next", NULL, NULL},
    {SAY_BEHIND, "behind", "behind", NULL, NULL},
    {SAY_WHEEL, NULL, "wheel", NULL, NULL},
    {SAY_BAG, "bag", "bag", NULL, NULL},
    {SAY_RIDER, "rider", "rider", NULL, NULL},
    {SAY_HORSE, "horse", "horse", NULL, NULL},
    {SAY_QUESTS, "quests", "quests", NULL, NULL},
    {SAY_MEDALS, "medals", "medals", NULL, NULL},
    {SAY_HELP, "help", "help", NULL, NULL},
    {SAY_QUICK_SAVE, "save", "save", NULL, NULL},
};

static tab_t tab;
static float top, waited;
static int row_id, waiting, dragged;
static bool released;
static menu_action_t action;

static void show_tab(tab_t wanted)
{
    tab = wanted;
    waiting = 0;
    ui_focus(LIST_TABS, FIRST_TAB + (int)wanted);
    ui_focus(LIST_ROWS, 0);
}

void book_open(void)
{
    show_tab(TAB_GENERAL);
    ui_activate(LIST_TABS);
}

bool book_waits(void)
{
    return waiting != 0;
}

bool book_back(void)
{
    if (ui_active() != LIST_ROWS)
        return false;
    ui_activate(LIST_TABS);
    return true;
}

void book_turn(int by)
{
    ui_activate(LIST_TABS);
    show_tab((tab_t)((tab + by + TABS) % TABS));
}

static void name_row(int id, const char *name)
{
    float warm = id ? ui_warmth(id) : 0.0f, middle = top + ROW / 2.0f, width = draw_text_width(FONT_TEXT, TEXT_SIZE, name), x = LEFT + 7.0f * warm;
    parts_mark(x - 6.0f, middle + 11.0f, width + 32.0f, 11.0f, warm, 1.0f);
    draw_text(FONT_TEXT, TEXT_SIZE, x, middle + 7.6f, ALIGN_LEFT, id ? draw_mix(parts_text, parts_white, warm) : draw_color("#7d89a6", 1.0f), name);
}

static bool over_arrow(bool right)
{
    float x = LEFT + WIDTH - (right ? ARROW : VALUE_WIDTH);
    return ui_over((SDL_FRect){x, top, ARROW, ROW});
}

static int row_step(int id, bool whole_row)
{
    bool pressed = ui_item(id, (SDL_FRect){LEFT - 8.0f, top, WIDTH + 16.0f, ROW}), mouse = input.device == DEVICE_MOUSE;
    int step = ui_change(id);
    if (pressed && mouse && (over_arrow(false) || over_arrow(true)))
        step = over_arrow(true) ? 1 : -1;
    else if (pressed && (whole_row || !mouse))
        step = 1;
    for (int i = 0; i < 2; i++) {
        bool lit = mouse && ui_pointed(id) && over_arrow(i == 1);
        parts_arrow(LEFT + WIDTH - (i ? ARROW : VALUE_WIDTH * 2.0f - ARROW) / 2.0f, top + ROW / 2.0f, i == 1, lit ? 1.0f : 0.62f + 0.3f * ui_warmth(id));
    }
    return step;
}

static int choice(phrase_t name, const char *value)
{
    int id = row_id++, step = row_step(id, true);
    name_row(id, phrase(name));
    draw_fitting(FONT_BOLD, TEXT_SIZE, LEFT + WIDTH - VALUE_WIDTH / 2.0f, top + ROW / 2.0f + 7.6f, VALUE_WIDTH - ARROW * 2.0f, ALIGN_CENTER, parts_white, value);
    top += ROW;
    return step;
}

static bool toggle(phrase_t name, bool *flag, phrase_t on, phrase_t off)
{
    if (!choice(name, phrase(*flag ? on : off)))
        return false;
    *flag = !*flag;
    return true;
}

static bool slider(phrase_t name, int *value, int least)
{
    int id = row_id++, before = *value;
    float left = LEFT + WIDTH - VALUE_WIDTH + ARROW + 6.0f, middle = top + ROW / 2.0f;
    char percent[16];
    bool over = ui_over((SDL_FRect){left - 10.0f, top + 4.0f, BAR + 20.0f, ROW - 8.0f}), grabs = over && input.clicked && input.device == DEVICE_MOUSE;
    int step = row_step(id, false);
    *value = SDL_clamp(*value + step, least, SETTING_STEPS);
    if (grabs)
        dragged = id;
    if (!input.held)
        dragged = 0;
    if (dragged == id)
        *value = SDL_clamp((int)SDL_roundf((input.pointer.x - left) / BAR * SETTING_STEPS), least, SETTING_STEPS);
    float at = BAR * (float)*value / SETTING_STEPS;
    SDL_snprintf(percent, sizeof percent, "%d %%", *value * 100 / SETTING_STEPS);
    name_row(id, phrase(name));
    draw_box((SDL_FRect){left, middle - 4.0f, BAR, 8.0f}, draw_color("#33405e", 1.0f));
    draw_box((SDL_FRect){left, middle - 4.0f, at, 8.0f}, parts_white);
    parts_knob(left + at, middle);
    draw_text(FONT_BOLD, 20.0f, LEFT + WIDTH - ARROW - 1.0f, middle + 6.8f, ALIGN_RIGHT, parts_white, percent);
    top += ROW;
    return *value != before;
}

static void later(phrase_t name)
{
    name_row(0, phrase(name));
    draw_text(FONT_TEXT, 19.0f, LEFT + WIDTH - VALUE_WIDTH / 2.0f, top + ROW / 2.0f + 6.5f, ALIGN_CENTER, draw_color("#7d89a6", 1.0f), phrase(SAY_COMING));
    top += ROW;
}

static bool link(phrase_t name)
{
    int id = row_id++;
    bool pressed = ui_item(id, (SDL_FRect){LEFT - 8.0f, top, WIDTH + 16.0f, ROW});
    name_row(id, phrase(name));
    top += ROW;
    return pressed;
}

static void paragraph(const char *text)
{
    top += 12.0f;
    top += draw_paragraph(FONT_TEXT, 21.0f, LEFT, parts_baseline(top, 30.0f, 21.0f), 620.0f, 30.0f, draw_color("#d5dbe8", 1.0f), text);
}

static void draw_general(void)
{
    static int language = -1;
    bool any = false, better = !preferences.original;
    for (int i = 0; i < GAME_LANGUAGES; i++)
        any |= games_has_language(i);
    if (any && (language < 0 || !games_has_language(language)))
        language = games_language();
    int step = any ? choice(SAY_GAME_LANGUAGE, game_language_names[language]) : 0;
    for (int i = 0; step && i < GAME_LANGUAGES; i++) {
        language = (language + step + GAME_LANGUAGES) % GAME_LANGUAGES;
        if (games_has_language(language)) {
            games_set_language(language);
            break;
        }
    }
    if (choice(SAY_LAUNCHER_LANGUAGE, phrases_speech == SPEECH_GERMAN ? "Deutsch" : "English")) {
        phrases_speech = phrases_speech == SPEECH_GERMAN ? SPEECH_ENGLISH : SPEECH_GERMAN;
        preferences_save();
    }
    if (toggle(SAY_AUTOSAVE, &settings.autosave, SAY_ON, SAY_OFF))
        controls_save();
    if (toggle(SAY_IMPROVEMENTS, &better, SAY_ON, SAY_OFF)) {
        preferences.original = !better;
        preferences_save();
    }
    paragraph(phrase(SAY_IMPROVEMENTS_NOTE));
    if (!any)
        paragraph(phrase(SAY_LANGUAGE_LATER));
}

static void draw_sharper(void)
{
    char text[16];
    int game = preferences.game;
    bool busy = sharpening_game() >= 0, done = sharpening_done(game);
    if (busy)
        SDL_snprintf(text, sizeof text, "%d %%", (int)(sharpening_progress() * 100.0f));
    else
        SDL_strlcpy(text, phrase(!done ? SAY_MAKE : settings.sharp ? SAY_ON : SAY_OFF), sizeof text);
    if (!choice(SAY_SHARPER_TEXTURES, text) || busy)
        return;
    if (!done) {
        settings.sharp = true;
        sharpening_start(game);
    } else {
        settings.sharp = !settings.sharp;
    }
    controls_save();
}

static void draw_picture_page(void)
{
    char size[32];
    SDL_snprintf(size, sizeof size, "%d x %d", window_sizes[preferences.size][0], window_sizes[preferences.size][1]);
    int step = choice(SAY_LAUNCHER_DISPLAY, phrase((phrase_t)(SAY_BORDERLESS + preferences.display)));
    if (step) {
        preferences.display = (preferences.display + step + DISPLAYS) % DISPLAYS;
        action = MENU_WINDOW;
    }
    if (toggle(SAY_GAME_DISPLAY, &settings.fullscreen, SAY_BORDERLESS, SAY_IN_WINDOW))
        controls_save();
    step = choice(SAY_WINDOW_SIZE, size);
    if (step) {
        preferences.size = (preferences.size + step + WINDOW_SIZES) % WINDOW_SIZES;
        preferences_save();
    }
    step = choice(SAY_SMOOTHER_EDGES, settings.edges == EDGES_AUTOMATIC ? phrase(SAY_AUTOMATIC) : settings.edges ? settings_edges[settings.edges] : phrase(SAY_OFF));
    if (step) {
        settings.edges = (settings.edges + step + SETTING_EDGES) % SETTING_EDGES;
        controls_save();
    }
    draw_sharper();
    later(SAY_MORE_FRAMES);
    paragraph(phrase(SAY_SHARPER_NOTE));
}

static void draw_sound(void)
{
    bool music = slider(SAY_MUSIC, &settings.music, 0), effects = slider(SAY_EFFECTS, &settings.effects, 0);
    if (music || effects)
        controls_save();
}

static void draw_cell(int id, float middle, const char *picture, const char *text, bool button)
{
    float y = top + BIND_ROW / 2.0f, warm = id ? ui_warmth(id) : 0.0f;
    if (id && waiting == id)
        draw_text(FONT_TEXT, 19.0f, middle, y + 6.5f, ALIGN_CENTER, parts_white, phrase(button ? SAY_PRESS_BUTTON : SAY_PRESS_KEY));
    else if (picture)
        draw_prompt(picture, middle, y, 34.0f + 4.0f * warm, id ? 1.0f : 0.62f);
    else if (text)
        draw_fitting(FONT_BOLD, 18.0f, middle, y + 6.0f, CELL, ALIGN_CENTER, parts_white, text);
    if (waiting != id)
        parts_mark(middle - 31.0f, y + 15.0f, 62.0f, 10.0f, warm, 1.0f);
}

static void wait_for(int id)
{
    waiting = id;
    waited = 0.0f;
    released = false;
}

static void draw_binding(int number)
{
    const binding_t *binding = &bindings[number];
    char picture[40];
    const SDL_FRect keys = {KEY_MIDDLE - CELL / 2.0f, top + 2.0f, CELL, BIND_ROW - 4.0f}, buttons = {BUTTON_MIDDLE - CELL / 2.0f, top + 2.0f, CELL, BIND_ROW - 4.0f};
    draw_text(FONT_TEXT, TEXT_SIZE, LEFT, top + BIND_ROW / 2.0f + 7.6f, ALIGN_LEFT, parts_text, phrase(binding->name));
    if (binding->key) {
        const char *name = controls_key_picture(binding->key);
        bool other = !strcmp(name, "other");
        SDL_snprintf(picture, sizeof picture, "key_%s", name);
        if (ui_cell(FIRST_KEY + number, keys, 1) && !waiting)
            wait_for(FIRST_KEY + number);
        draw_cell(FIRST_KEY + number, KEY_MIDDLE, other ? NULL : picture, controls_key_name(binding->key), false);
    } else if (binding->shown_key) {
        draw_cell(0, KEY_MIDDLE, binding->shown_key, NULL, false);
    }
    SDL_snprintf(picture, sizeof picture, "%s_%s", gamepad_family(), binding->button ? controls_button_name(binding->button) : binding->shown_button);
    if (binding->button && ui_cell(FIRST_BUTTON + number, buttons, 2) && !waiting)
        wait_for(FIRST_BUTTON + number);
    draw_cell(binding->button ? FIRST_BUTTON + number : 0, BUTTON_MIDDLE, picture, NULL, true);
    top += BIND_ROW;
}

static void take_binding(float seconds)
{
    bool button = waiting >= FIRST_BUTTON;
    const binding_t *binding = waiting ? &bindings[waiting - (button ? FIRST_BUTTON : FIRST_KEY)] : NULL;
    int pad = gamepad_pressed_input();
    if (!binding)
        return;
    waited += seconds;
    if (!pad && !input.key)
        released = true;
    if (input.key == SDL_SCANCODE_ESCAPE || waited > WAIT_TIME) {
        waiting = 0;
    } else if (released && waited > WAIT_LEAST && (button ? pad != 0 : input.key != 0)) {
        controls_change(button ? binding->button : binding->key, button ? 0 : input.key, button ? pad : 0);
        log_line("%s changed", button ? binding->button : binding->key);
        waiting = 0;
    }
    input.confirm = input.clicked = input.back = input.previous = input.next = false;
    input.x = input.y = 0;
}

static void draw_controls(void)
{
    bool modern = !settings.classic, change = toggle(SAY_WALKING, &modern, SAY_MODERN, SAY_ORIGINAL);
    if (change) {
        settings.classic = !modern;
        settings.controls_chosen = true;
    }
    change |= slider(SAY_CAMERA_SPEED, &settings.camera_speed, 1);
    change |= toggle(SAY_INVERT, &settings.invert_camera, SAY_ON, SAY_OFF);
    change |= toggle(SAY_SWAP, &settings.swap_sticks, SAY_ON, SAY_OFF);
    change |= toggle(SAY_VIBRATION, &gamepad_vibration, SAY_ON, SAY_OFF);
    static const char *const looks[LOOKS] = {NULL, "Xbox", "PlayStation", "Switch"};
    int turn = choice(SAY_BUTTON_LOOK, settings.look == LOOK_AUTOMATIC ? phrase(SAY_AUTOMATIC) : looks[settings.look]);
    if (turn) {
        settings.look = (settings.look + turn + LOOKS) % LOOKS;
        change = true;
    }
    if (toggle(SAY_BUTTON_PICTURES, &settings.white_buttons, SAY_WHITE, SAY_COLORED)) {
        change = true;
        draw_forget_prompts();
    }
    if (change)
        controls_save();
    top += 22.0f;
    draw_text(FONT_BOLD, 19.0f, KEY_MIDDLE, top + 18.0f, ALIGN_CENTER, parts_quiet, phrase(SAY_KEY));
    draw_text(FONT_BOLD, 19.0f, BUTTON_MIDDLE, top + 18.0f, ALIGN_CENTER, parts_quiet, phrase(SAY_CONTROLLER));
    top += 30.0f;
    for (int i = 0; i < (int)SDL_arraysize(bindings); i++)
        draw_binding(i);
}

static void draw_extras(void)
{
    const float left = LEFT + 300.0f, size = 48.0f, step = 53.0f;
    float start = top, end = top;
    bool any = false;
    for (int i = 0; i < GAMES; i++)
        any |= artworks[i].shown;
    if (!any) {
        paragraph(phrase(SAY_EXTRAS_LATER));
        return;
    }
    if (artwork_map.id)
        draw_picture(&artwork_map, (SDL_FRect){LEFT, start + 4.0f, 264.0f, 528.0f}, parts_white);
    for (int i = 0; i < GAMES; i++) {
        const artwork_t *art = &artworks[i];
        if (!art->shown)
            continue;
        draw_text(FONT_BOLD, 21.0f, left, end + 22.0f, ALIGN_LEFT, parts_white, games[i].name);
        for (int k = 0; k < art->medal_count; k++)
            draw_picture(&art->medals[k], (SDL_FRect){left + (float)(k % 9) * step, end + 32.0f + (float)(k / 9) * step, size, size}, parts_white);
        end += 32.0f + (float)((art->medal_count + 8) / 9) * step + 12.0f;
    }
    top = SDL_max(end, start + 532.0f);
}

static void open_place(const char *path)
{
    char url[640];
    SDL_snprintf(url, sizeof url, "file:///%s", path);
    if (!SDL_OpenURL(url))
        log_line("%s does not open: %s", path, SDL_GetError());
}

static void draw_about(void)
{
    static const phrase_t parts[] = {SAY_FAN_PROJECT, SAY_OWN_COPY, SAY_LICENCE, SAY_THANKS, SAY_MATERIAL};
    char text[64];
    if (link(SAY_SETTINGS_FOLDER))
        open_place(games_settings_folder());
    if (link(SAY_OPEN_LOG))
        open_place(options.log);
    for (size_t i = 0; i < SDL_arraysize(parts); i++)
        paragraph(phrase(parts[i]));
    SDL_snprintf(text, sizeof text, phrase(SAY_VERSION), SR_VERSION);
    paragraph(text);
}

static void draw_mods(void)
{
    paragraph(phrase(SAY_MODS_WHAT));
    paragraph(phrase(SAY_MODS_WHEN));
}

static void draw_tabs(void)
{
    static const phrase_t names[TABS] = {SAY_GENERAL, SAY_PICTURE, SAY_SOUND, SAY_CONTROLS, SAY_MODS, SAY_EXTRAS, SAY_ABOUT};
    const float text_left = TABS_LEFT + 42.0f, size = 26.0f, leave = TABS_TOP + TAB_STEP * TABS + 62.0f;
    draw_text(FONT_TITLE, TITLE_SIZE, TABS_LEFT, parts_baseline(TITLE_TOP, TITLE_LINE, TITLE_SIZE), ALIGN_LEFT, parts_white, phrase(SAY_SETTINGS));
    ui_list(LIST_TABS, (SDL_FRect){0, 0, LEFT - 40.0f, STAGE_HEIGHT}, false);
    ui_list_end(0.0f);
    for (int i = 0; i < TABS; i++) {
        float y = TABS_TOP + TAB_STEP * (float)i, width = draw_text_width(FONT_BOLD, size, phrase(names[i]));
        bool open = i == (int)tab;
        if (ui_item(FIRST_TAB + i, (SDL_FRect){TABS_LEFT - 8.0f, y, TABS_WIDTH, TAB_STEP}))
            show_tab((tab_t)i);
        if (open)
            parts_mark(text_left - 6.0f, y + 37.0f, width + 32.0f, 11.0f, 1.0f, 0.5f + 0.5f * ui_warmth(FIRST_TAB + i));
        parts_icon((icon_t)i, TABS_LEFT - 1.0f, y + 9.0f, 31.0f, open || ui_pointed(FIRST_TAB + i) ? 1.0f : 0.72f);
        draw_text(FONT_BOLD, size, text_left, parts_baseline(y, TAB_STEP, size), ALIGN_LEFT, open || ui_pointed(FIRST_TAB + i) ? parts_white : parts_text, phrase(names[i]));
    }
    if (parts_back(LEAVE, (SDL_FPoint){TABS_LEFT, leave}, TABS_WIDTH, size, 34.0f))
        menu_open(PAGE_MAIN);
}

menu_action_t book_draw(float seconds)
{
    static void (*const pages[TABS])(void) = {draw_general, draw_picture_page, draw_sound, draw_controls, draw_mods, draw_extras, draw_about};
    static const phrase_t names[TABS] = {SAY_GENERAL, SAY_PICTURE, SAY_SOUND, SAY_CONTROLS, SAY_MODS, SAY_EXTRAS, SAY_ABOUT};
    const SDL_FRect view = {LEFT - 20.0f, VIEW_TOP, WIDTH + 48.0f, VIEW_HEIGHT};
    float part;
    action = MENU_NOTHING;
    take_binding(seconds);
    draw_tabs();
    draw_text(FONT_TITLE, TITLE_SIZE, LEFT, parts_baseline(TITLE_TOP, TITLE_LINE, TITLE_SIZE), ALIGN_LEFT, parts_white, phrase(names[tab]));
    float offset = ui_list(LIST_ROWS, view, true);
    draw_clip(VIEW_TOP, VIEW_TOP + VIEW_HEIGHT, 16.0f, 18.0f);
    row_id = FIRST_ROW;
    top = VIEW_TOP + START - offset;
    pages[tab]();
    float height = top + offset - VIEW_TOP + START;
    draw_clip(0, 0, 0, 0);
    ui_list_end(height);
    float at = ui_scrolled(LIST_ROWS, &part), track = VIEW_HEIGHT - 32.0f;
    if (at >= 0.0f)
        draw_box((SDL_FRect){LEFT + WIDTH + 18.0f, VIEW_TOP + 16.0f + track * (1.0f - part) * at, 3.0f, track * part}, draw_color("#54678f", 1.0f));
    if (ui_active() == LIST_TABS && input.x > 0 && row_id > FIRST_ROW) {
        ui_activate(LIST_ROWS);
        input.x = 0;
    }
    return action;
}

void book_follow(void)
{
    int focused = ui_focused(LIST_TABS) - FIRST_TAB;
    if (ui_active() == LIST_TABS && focused >= 0 && focused < TABS && focused != (int)tab)
        show_tab((tab_t)focused);
    if (ui_active() == LIST_ROWS && input.x < 0) {
        ui_activate(LIST_TABS);
        input.x = 0;
    }
}
