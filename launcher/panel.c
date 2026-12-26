#include "panel.h"

#include <math.h>
#include <string.h>

#include "controls.h"
#include "draw.h"
#include "gamepad.h"
#include "games.h"
#include "log.h"
#include "phrases.h"
#include "pictures.h"
#include "preferences.h"
#include "settings.h"
#include "ui.h"
#include "work.h"

#define LEFT 268.0f
#define WIDTH 744.0f
#define TOP 188.0f
#define ROW 47.0f
#define BOTTOM 598.0f
#define FIRST 10
#define SECOND 60
#define CLOSE 200
#define SHOWN_SAVES 6
#define WAIT_TIME 8.0f
#define READY 0.35f

typedef enum { PAGE_MAIN, PAGE_KEYS, PAGE_BUTTONS, PAGE_SOURCE, PAGE_QUIT } page_t;

typedef struct {
    const char *function;
    phrase_t name;
} binding_t;

static const binding_t key_bindings[] = {
    {"forward", SAY_FORWARD}, {"back", SAY_BACKWARD}, {"left", SAY_LEFT}, {"right", SAY_RIGHT}, {"jump", SAY_JUMP},
    {"brake", SAY_BRAKE},     {"sprint", SAY_SPRINT}, {"menu", SAY_MENU}, {"map", SAY_MAP},
};
static const binding_t button_bindings[] = {
    {"click", SAY_USE},     {"cancel", SAY_CANCEL},   {"jump", SAY_JUMP},         {"brake", SAY_BRAKE},
    {"sprint", SAY_SPRINT}, {"menu", SAY_MENU},       {"map", SAY_MAP},           {"windows", SAY_WINDOWS},
    {"previous", SAY_PREVIOUS}, {"next", SAY_NEXT},   {"behind", SAY_BEHIND},
};
static const phrase_t tab_names[TABS] = {SAY_SAVES, SAY_DISC, SAY_PICTURE, SAY_SOUND, SAY_CONTROLS, SAY_LANGUAGE, SAY_ABOUT};

static const SDL_FColor cream = {0.96f, 0.93f, 0.84f, 1}, pale = {0.76f, 0.78f, 0.69f, 1}, gold = {1.0f, 0.80f, 0.44f, 1};
static const SDL_FColor ink = {0.07f, 0.05f, 0.03f, 1}, line_color = {0.96f, 0.93f, 0.84f, 0.16f}, warm_white = {1.0f, 0.94f, 0.84f, 1};

static texture_t board;
static bool open_now, dialog_open;
static float shown, tab_x, tab_width, waited;
static tab_t tab;
static page_t page;
static int waiting = -1, chosen_row, source_game, first_save, drive_count;
static bool released;
static drive_t drives[DRIVES];
static char picked[1024], message[160];
static SDL_AtomicInt picked_ready;
static panel_action_t action;

bool panel_start(void)
{
    picture_t picture = {"board.jpg", &board, true, NULL};
    return pictures_load(&picture, 1);
}

static void show(tab_t new_tab, page_t new_page)
{
    tab = new_tab;
    page = new_page;
    waiting = -1;
    first_save = 0;
    message[0] = 0;
    ui_focus(LAYER_PANEL, FIRST);
}

void panel_open(tab_t new_tab)
{
    open_now = true;
    show(new_tab, PAGE_MAIN);
    if (new_tab == TAB_DISC || new_tab == TAB_SAVES)
        games_refresh();
}

void panel_ask_source(int game)
{
    source_game = game;
    drive_count = work_drives(drives);
    work_forget();
    show(TAB_DISC, PAGE_SOURCE);
}

void panel_ask_quit(void)
{
    open_now = true;
    show(TAB_DISC, PAGE_QUIT);
}

bool panel_is_open(void)
{
    return open_now;
}

float panel_shown(void)
{
    return shown;
}

int panel_row(void)
{
    return chosen_row;
}

static void close_panel(void)
{
    open_now = false;
    waiting = -1;
    if (work.state != WORK_RUNNING)
        work_forget();
}

void panel_take_source(const char *path)
{
    if (work_start(path, source_game))
        show(TAB_DISC, PAGE_MAIN);
}

static void SDLCALL take_picked(void *data, const char *const *files, int filter)
{
    (void)data;
    (void)filter;
    dialog_open = false;
    if (!files || !files[0]) {
        if (!files)
            log_line("the file window does not open: %s", SDL_GetError());
        return;
    }
    SDL_strlcpy(picked, files[0], sizeof picked);
    SDL_SetAtomicInt(&picked_ready, 1);
}

static SDL_FRect row_area(int line)
{
    return (SDL_FRect){LEFT, TOP + (float)line * ROW, WIDTH, ROW - 5.0f};
}

static SDL_FRect right_part(SDL_FRect area, float width)
{
    return (SDL_FRect){area.x + area.w - width - 16.0f, area.y, width, area.h};
}

static void label(SDL_FRect area, const char *text)
{
    area.x += 16.0f;
    area.w = 420.0f;
    draw_label(FONT_BOLD, 20.0f, area, ALIGN_LEFT, cream, text);
    draw_box((SDL_FRect){LEFT, area.y + area.h + 1.8f, WIDTH, 1.0f}, 0, 0, line_color);
}

static int choice(int id, int line, const char *name, const char *value)
{
    SDL_FRect area = row_area(line), part = right_part(area, 270.0f);
    bool clicked = ui_button(id, area);
    int step = ui_change(id);
    float warm = ui_warmth(id), reach = SDL_max(draw_text_width(FONT_TEXT, 20.0f, value) / 2 + 26.0f, 84.0f), middle = part.x + part.w - 100.0f;
    label(area, name);
    draw_label(FONT_TEXT, 20.0f, (SDL_FRect){middle - 100, area.y, 200, area.h}, ALIGN_CENTER, cream, value);
    draw_label(FONT_BOLD, 26.0f, (SDL_FRect){middle - reach - 10, area.y, 20, area.h}, ALIGN_CENTER, draw_faded(gold, 0.55f + 0.45f * warm), "‹");
    draw_label(FONT_BOLD, 26.0f, (SDL_FRect){middle + reach - 10, area.y, 20, area.h}, ALIGN_CENTER, draw_faded(gold, 0.55f + 0.45f * warm), "›");
    if (clicked)
        step = input.device == DEVICE_MOUSE && input.pointer.x < middle && input.pointer.x > middle - reach - 30.0f ? -1 : 1;
    return step;
}

static bool toggle(int id, int line, const char *name, bool *flag)
{
    SDL_FRect area = row_area(line), part = right_part(area, 52.0f);
    bool change = ui_button(id, area) || ui_change(id) == (*flag ? -1 : 1);
    if (change)
        *flag = !*flag;
    SDL_FRect track = {part.x, area.y + area.h / 2 - 12.0f, 52.0f, 24.0f};
    label(area, name);
    draw_label(FONT_TEXT, 20.0f, (SDL_FRect){part.x - 80, area.y, 66, area.h}, ALIGN_RIGHT, *flag ? cream : pale, phrase(*flag ? SAY_ON : SAY_OFF));
    draw_box(track, 12.0f, 0, *flag ? gold : (SDL_FColor){0.05f, 0.07f, 0.05f, 1});
    draw_box(track, 12.0f, 1.2f, *flag ? gold : pale);
    draw_box((SDL_FRect){track.x + (*flag ? 31.0f : 4.0f), track.y + 3.5f, 17.0f, 17.0f}, 8.5f, 0, *flag ? ink : pale);
    return change;
}

static bool slider(int id, int line, const char *name, int *value, int least)
{
    SDL_FRect area = row_area(line), part = right_part(area, 250.0f);
    SDL_FRect track = {part.x, area.y + area.h / 2 - 3.0f, 210.0f, 6.0f};
    int before = *value;
    char number[8];
    ui_button(id, area);
    *value = SDL_clamp(*value + ui_change(id), least, SETTING_STEPS);
    if (input.device == DEVICE_MOUSE && input.held && ui_here(id) && input.pointer.x > track.x - 14.0f && input.pointer.x < track.x + track.w + 14.0f)
        *value = SDL_clamp((int)((input.pointer.x - track.x) / track.w * SETTING_STEPS + 0.5f), least, SETTING_STEPS);
    float at = track.w * (float)*value / SETTING_STEPS;
    SDL_snprintf(number, sizeof number, "%d", *value);
    label(area, name);
    draw_box(track, 3.0f, 0, (SDL_FColor){0.05f, 0.07f, 0.05f, 1});
    draw_box(track, 3.0f, 1.0f, draw_faded(pale, 0.7f));
    draw_box((SDL_FRect){track.x, track.y, at, track.h}, 3.0f, 0, gold);
    draw_box((SDL_FRect){track.x + at - 9.0f, track.y - 6.0f, 18.0f, 18.0f}, 9.0f, 0, gold);
    draw_label(FONT_TEXT, 20.0f, right_part(area, 24.0f), ALIGN_RIGHT, cream, number);
    return *value != before;
}

static bool button(int id, SDL_FRect area, const char *text, bool main)
{
    bool pressed = ui_button(id, area);
    float warm = ui_warmth(id);
    SDL_FColor fill = main ? (SDL_FColor){0.86f + 0.14f * warm, 0.64f + 0.20f * warm, 0.28f + 0.26f * warm, 1} : draw_faded(gold, warm);
    draw_box(area, 4.0f, 0, fill);
    draw_box(area, 4.0f, 1.4f, main ? fill : gold);
    SDL_FColor color = main ? ink : (SDL_FColor){cream.r + (ink.r - cream.r) * warm, cream.g + (ink.g - cream.g) * warm, cream.b + (ink.b - cream.b) * warm, 1};
    area.x += 12.0f;
    area.w -= 24.0f;
    draw_label(FONT_BOLD, 19.0f, area, ALIGN_CENTER, color, text);
    return pressed;
}

static bool line_button(int id, int line, const char *text, const char *note)
{
    SDL_FRect area = row_area(line);
    bool pressed = ui_button(id, area);
    label(area, text);
    if (note)
        draw_label(FONT_TEXT, 18.0f, right_part(area, 300.0f), ALIGN_RIGHT, pale, note);
    else
        draw_label(FONT_BOLD, 26.0f, right_part(area, 20.0f), ALIGN_RIGHT, draw_faded(gold, 0.55f + 0.45f * ui_warmth(id)), "›");
    return pressed;
}

static void draw_bindings(const binding_t *bindings, int count, bool buttons)
{
    const float half = WIDTH / 2 - 8.0f;
    int rows = (count + 1) / 2;
    char name[40];
    for (int i = 0; i < count; i++) {
        SDL_FRect area = {LEFT + (i < rows ? 0 : half + 16.0f), TOP + (float)(i % rows) * ROW, half, ROW - 5.0f};
        const char *input_name = controls_button_name(bindings[i].function), *picture = controls_key_picture(bindings[i].function);
        if (ui_button(FIRST + i, area) && waiting < 0) {
            waiting = i;
            waited = 0.0f;
            released = false;
        }
        draw_label(FONT_BOLD, 20.0f, (SDL_FRect){area.x + 16, area.y, 200, area.h}, ALIGN_LEFT, cream, phrase(bindings[i].name));
        draw_box((SDL_FRect){area.x, area.y + area.h + 1.8f, half, 1.0f}, 0, 0, line_color);
        SDL_FRect part = {area.x + half - 156.0f, area.y, 140.0f, area.h};
        if (waiting == i) {
            draw_label(FONT_BOLD, 18.0f, part, ALIGN_RIGHT, gold, phrase(buttons ? SAY_PRESS_BUTTON : SAY_PRESS_KEY));
        } else if (buttons || strcmp(picture, "other")) {
            SDL_snprintf(name, sizeof name, "%s_%s", buttons ? gamepad_family() : "key", buttons ? input_name : picture);
            draw_prompt(name, area.x + half - 34.0f, area.y + area.h / 2, 36.0f, 1.0f);
        } else {
            draw_label(FONT_TEXT, 18.0f, part, ALIGN_RIGHT, cream, controls_key_name(bindings[i].function));
        }
    }
    if (button(SECOND, (SDL_FRect){LEFT, BOTTOM - 40.0f, 150.0f, 40.0f}, phrase(SAY_BACK), false) && waiting < 0)
        show(TAB_CONTROLS, PAGE_MAIN);
}

static void take_binding(const binding_t *bindings, bool buttons, float seconds)
{
    int pad = gamepad_pressed_input();
    waited += seconds;
    if (!pad && !input.key)
        released = true;
    if (input.key == SDL_SCANCODE_ESCAPE || waited > WAIT_TIME) {
        waiting = -1;
    } else if (released && waited > READY && (buttons ? pad != 0 : input.key != 0)) {
        controls_change(bindings[waiting].function, buttons ? 0 : input.key, buttons ? pad : 0);
        log_line("%s changed", bindings[waiting].function);
        waiting = -1;
    }
}

static void draw_saves(void)
{
    game_t *game = &games[preferences.game];
    char text[256];
    int step = choice(FIRST, 0, "", game->name), row = ui_focused() - FIRST - 1;
    draw_label(FONT_TITLE, 24.0f, (SDL_FRect){LEFT + 16, TOP, 400, ROW - 5}, ALIGN_LEFT, cream, phrase(SAY_SAVES));
    if (step) {
        preferences.game = (preferences.game + step + GAMES) % GAMES;
        preferences_save();
        first_save = 0;
        message[0] = 0;
        return;
    }
    if (input.wheel)
        first_save -= input.wheel;
    if (row >= 0 && row < SAVES && input.device != DEVICE_MOUSE)
        first_save = SDL_clamp(first_save, row - SHOWN_SAVES + 2, row ? row - 1 : 0);
    first_save = SDL_clamp(first_save, 0, SDL_max(game->save_count - SHOWN_SAVES, 0));
    for (int i = first_save; i < game->save_count && i < first_save + SHOWN_SAVES; i++) {
        SDL_FRect area = row_area(i - first_save + 1), copy = {LEFT + WIDTH - 126.0f, area.y + 4.0f, 110.0f, area.h - 8.0f};
        area.w -= 140.0f;
        if (ui_button(FIRST + 1 + i, area) && game->state == GAME_PLAYABLE) {
            chosen_row = i;
            action = PANEL_PLAY;
        }
        draw_label(FONT_BOLD, 20.0f, (SDL_FRect){area.x + 16, area.y, 250, area.h}, ALIGN_LEFT, cream, game->saves[i].name);
        draw_label(FONT_TEXT, 18.0f, (SDL_FRect){area.x + 280, area.y, 220, area.h}, ALIGN_LEFT, pale, phrases_date(game->saves[i].time));
        if (game->state == GAME_PLAYABLE)
            draw_label(FONT_BOLD, 18.0f, (SDL_FRect){area.x + area.w - 100, area.y, 88, area.h}, ALIGN_RIGHT, draw_faded(gold, ui_warmth(FIRST + 1 + i)), phrase(SAY_RIDE));
        draw_box((SDL_FRect){LEFT, area.y + area.h + 1.8f, WIDTH, 1.0f}, 0, 0, line_color);
        if (button(FIRST + 1 + SAVES + i, copy, phrase(SAY_BACK_UP), false)) {
            char name[96];
            bool ok = games_back_up(preferences.game, i, name, sizeof name);
            SDL_snprintf(message, sizeof message, phrase(ok ? SAY_BACKED_UP : SAY_NOT_BACKED_UP), name);
        }
    }
    if (!game->save_count) {
        draw_text(FONT_BOLD, 21.0f, LEFT + 16, TOP + 92, ALIGN_LEFT, cream, phrase(SAY_NO_SAVES));
        SDL_snprintf(text, sizeof text, phrase(SAY_NO_SAVES_HERE), game->name);
        draw_text(FONT_TEXT, 19.0f, LEFT + 16, TOP + 122, ALIGN_LEFT, pale, text);
    }
    if (message[0])
        draw_text(FONT_TEXT, 18.0f, LEFT + 16, BOTTOM - 56.0f, ALIGN_LEFT, gold, message);
    if (game->state == GAME_PLAYABLE && button(CLOSE - 2, (SDL_FRect){LEFT, BOTTOM - 40.0f, 250.0f, 40.0f}, phrase(SAY_START_MENU), !game->save_count)) {
        chosen_row = -1;
        action = PANEL_PLAY;
    }
    if (game->save_count && button(CLOSE - 1, (SDL_FRect){LEFT + 264.0f, BOTTOM - 40.0f, 160.0f, 40.0f}, phrase(SAY_OPEN_FOLDER), false)) {
        SDL_snprintf(text, sizeof text, "file:///%s", game->saves_folder);
        SDL_OpenURL(text);
    }
}

static void draw_disc_list(void)
{
    draw_label(FONT_TITLE, 24.0f, (SDL_FRect){LEFT + 16, TOP, 700, ROW - 5}, ALIGN_LEFT, cream, phrase(SAY_LOAD_DISC));
    for (int i = 0; i < GAMES; i++) {
        const game_t *game = &games[i];
        SDL_FRect area = row_area(i + 1);
        bool missing = game->state == GAME_MISSING;
        if (!missing) {
            SDL_FRect unload = {LEFT + WIDTH - 126.0f, area.y + 4.0f, 110.0f, area.h - 8.0f};
            area.w -= 140.0f;
            if (button(FIRST + GAMES + i, unload, phrase(SAY_UNLOAD), false))
                SDL_snprintf(message, sizeof message, phrase(games_unload(i) ? SAY_UNLOADED : SAY_NOT_UNLOADED), game->name);
        }
        if (ui_button(FIRST + i, area))
            panel_ask_source(i);
        draw_label(FONT_BOLD, 20.0f, (SDL_FRect){area.x + 16, area.y, 190, area.h}, ALIGN_LEFT, cream, game->name);
        draw_box((SDL_FRect){LEFT, area.y + area.h + 1.8f, WIDTH, 1.0f}, 0, 0, line_color);
        draw_label(FONT_TEXT, 18.0f, (SDL_FRect){area.x + 220, area.y, 300, area.h}, ALIGN_LEFT, pale,
                   phrase(missing ? SAY_MISSING : game->state == GAME_READ ? SAY_ONLY_READ : SAY_READY));
        draw_label(FONT_BOLD, 19.0f, right_part(area, 160.0f), ALIGN_RIGHT, gold, phrase(missing ? SAY_LOAD : SAY_READ_AGAIN));
    }
    draw_text(FONT_TEXT, 18.0f, LEFT + 16, TOP + 5.0f * ROW + 32.0f, ALIGN_LEFT, message[0] ? gold : pale, message[0] ? message : phrase(SAY_OWN_DISC));
}

static void draw_sources(void)
{
    static const SDL_DialogFileFilter filters[] = {{"ISO, ZIP", "iso;zip"}};
    char text[256];
    int line = 1;
    SDL_snprintf(text, sizeof text, phrase(SAY_WHERE_FROM), games[source_game].name);
    draw_label(FONT_TITLE, 24.0f, (SDL_FRect){LEFT + 16, TOP, 700, ROW - 5}, ALIGN_LEFT, cream, text);
    if (games_was_unloaded(source_game)) {
        if (line_button(FIRST + DRIVES + 2, line++, phrase(SAY_PUT_BACK), NULL) && games_put_back(source_game)) {
            show(TAB_DISC, PAGE_MAIN);
            return;
        }
    }
    for (int i = 0; i < drive_count; i++, line++) {
        SDL_snprintf(text, sizeof text, phrase(SAY_DRIVE), drives[i].path);
        if (line_button(FIRST + i, line, text, drives[i].label))
            panel_take_source(drives[i].path);
    }
    if (line_button(FIRST + DRIVES, line, phrase(SAY_FILE), NULL) && !dialog_open) {
        dialog_open = true;
        SDL_ShowOpenFileDialog(take_picked, NULL, SDL_GL_GetCurrentWindow(), filters, SDL_arraysize(filters), NULL, false);
    }
    if (line_button(FIRST + DRIVES + 1, line + 1, phrase(SAY_FOLDER), NULL) && !dialog_open) {
        dialog_open = true;
        SDL_ShowOpenFolderDialog(take_picked, NULL, SDL_GL_GetCurrentWindow(), NULL, false);
    }
    draw_text(FONT_TEXT, 18.0f, LEFT + 16, TOP + (float)(line + 2) * ROW + 32.0f, ALIGN_LEFT, pale, phrase(SAY_OWN_DISC));
    if (button(SECOND, (SDL_FRect){LEFT, BOTTOM - 40.0f, 150.0f, 40.0f}, phrase(SAY_BACK), false))
        show(TAB_DISC, PAGE_MAIN);
}

static void draw_steps(void)
{
    static const phrase_t names[STEPS] = {SAY_STEP_READ, SAY_STEP_TRANSLATE, SAY_STEP_BUILD};
    char text[64];
    float all = work_progress();
    SDL_FRect bar = {LEFT + 16, TOP + 72, WIDTH - 32, 12};
    draw_label(FONT_TITLE, 28.0f, (SDL_FRect){LEFT + 16, TOP + 4, 560, 44}, ALIGN_LEFT, cream, games[work.game].name);
    SDL_snprintf(text, sizeof text, "%d %%", (int)(all * 100.0f));
    draw_label(FONT_TITLE, 28.0f, (SDL_FRect){LEFT + WIDTH - 116, TOP + 4, 100, 44}, ALIGN_RIGHT, gold, text);
    draw_box(bar, 6.0f, 0, (SDL_FColor){0.04f, 0.06f, 0.04f, 1});
    draw_box((SDL_FRect){bar.x, bar.y, SDL_max(bar.w * all, 12.0f), bar.h}, 6.0f, 0, gold);
    draw_box(bar, 6.0f, 1.0f, draw_faded(pale, 0.7f));
    for (int i = 0; i < STEPS; i++) {
        float y = TOP + 134.0f + (float)i * 38.0f;
        bool done = i < (int)work.step, now = i == (int)work.step;
        SDL_FRect mark = {LEFT + 18, y - 15, 18, 18};
        draw_box(mark, 9.0f, done ? 0 : 1.6f, done || now ? gold : draw_faded(pale, 0.6f));
        if (now)
            draw_box((SDL_FRect){mark.x + 5, mark.y + 5, 8, 8}, 4.0f, 0, gold);
        draw_text(now ? FONT_BOLD : FONT_TEXT, 21.0f, LEFT + 52, y, ALIGN_LEFT, now || done ? cream : pale, phrase(names[i]));
    }
    if (button(FIRST, (SDL_FRect){LEFT, BOTTOM - 40.0f, 150.0f, 40.0f}, phrase(SAY_STOP), false))
        work_stop();
}

static void draw_done(void)
{
    char text[256];
    const game_t *game = &games[work.game];
    if (work.playable) {
        SDL_snprintf(text, sizeof text, phrase(SAY_DONE_PLAYABLE), game->name);
        draw_text(FONT_TITLE, 30.0f, LEFT + 16, TOP + 48, ALIGN_LEFT, cream, text);
        if (button(FIRST, (SDL_FRect){LEFT + 16, TOP + 86, 190, 46}, phrase(SAY_RIDE), true)) {
            preferences.game = work.game;
            chosen_row = game->save_count ? 0 : -1;
            action = PANEL_PLAY;
        }
    } else {
        SDL_snprintf(text, sizeof text, phrase(SAY_DONE_READ), game->name);
        draw_paragraph(FONT_TEXT, 21.0f, LEFT + 16, TOP + 48, WIDTH - 32, cream, text);
    }
    if (button(FIRST + 1, (SDL_FRect){LEFT + 16 + (work.playable ? 204 : 0), TOP + (work.playable ? 86 : 116), 220, 46}, phrase(SAY_ANOTHER), !work.playable)) {
        work_forget();
        show(TAB_DISC, PAGE_MAIN);
    }
}

static void draw_failed(void)
{
    static const struct {
        const char *error;
        phrase_t text;
    } reasons[] = {
        {"unknown", SAY_FAILED_UNKNOWN},     {"nothing", SAY_FAILED_NOTHING}, {"broken", SAY_FAILED_BROKEN}, {"space", SAY_FAILED_SPACE},
        {"translate", SAY_FAILED_TRANSLATE}, {"build", SAY_FAILED_BUILD},     {"tools", SAY_FAILED_TOOLS},   {"stopped", SAY_STOPPED},
    };
    char text[256];
    SDL_snprintf(text, sizeof text, phrase(SAY_FAILED_OTHER), work.detail);
    for (size_t i = 0; i < SDL_arraysize(reasons); i++)
        if (!strcmp(work.error, reasons[i].error))
            SDL_strlcpy(text, phrase(reasons[i].text), sizeof text);
    draw_label(FONT_TITLE, 28.0f, (SDL_FRect){LEFT + 16, TOP + 4, 700, 44}, ALIGN_LEFT, cream, games[work.game].name);
    draw_paragraph(FONT_TEXT, 21.0f, LEFT + 16, TOP + 82, WIDTH - 32, cream, text);
    if (button(FIRST, (SDL_FRect){LEFT + 16, TOP + 150, 220, 46}, phrase(SAY_AGAIN), true))
        panel_ask_source(work.game);
    else if (button(FIRST + 1, (SDL_FRect){LEFT + 250, TOP + 150, 150, 46}, phrase(SAY_BACK), false))
        work_forget();
}

static void draw_disc(void)
{
    if (work.state == WORK_RUNNING)
        draw_steps();
    else if (work.state == WORK_DONE)
        draw_done();
    else if (work.state == WORK_FAILED)
        draw_failed();
    else if (page == PAGE_SOURCE)
        draw_sources();
    else
        draw_disc_list();
}

static void draw_picture_tab(void)
{
    char size[32];
    bool better = !preferences.original;
    SDL_snprintf(size, sizeof size, "%d x %d", window_sizes[preferences.size][0], window_sizes[preferences.size][1]);
    if (toggle(FIRST, 0, phrase(SAY_FULLSCREEN), &settings.fullscreen))
        controls_save();
    int step = choice(FIRST + 1, 1, phrase(SAY_WINDOW_SIZE), size);
    if (step) {
        preferences.size = (preferences.size + step + WINDOW_SIZES) % WINDOW_SIZES;
        preferences_save();
    }
    if (toggle(FIRST + 2, 2, phrase(SAY_LAUNCHER_FULLSCREEN), &preferences.fullscreen))
        action = PANEL_FULLSCREEN;
    if (toggle(FIRST + 3, 3, phrase(SAY_IMPROVEMENTS), &better)) {
        preferences.original = !better;
        preferences_save();
    }
    draw_paragraph(FONT_TEXT, 18.0f, LEFT + 16, TOP + 4.0f * ROW + 26.0f, WIDTH - 32, pale, phrase(SAY_IMPROVEMENTS_NOTE));
}

static void draw_sound_tab(void)
{
    bool music = slider(FIRST, 0, phrase(SAY_MUSIC), &settings.music, 0), effects = slider(FIRST + 1, 1, phrase(SAY_EFFECTS), &settings.effects, 0);
    if (music || effects)
        controls_save();
}

static void draw_controls_tab(void)
{
    bool change = choice(FIRST, 0, phrase(SAY_WALKING), phrase(settings.classic ? SAY_ORIGINAL : SAY_MODERN)) != 0;
    if (change) {
        settings.classic = !settings.classic;
        settings.controls_chosen = true;
    }
    change |= slider(FIRST + 1, 1, phrase(SAY_CAMERA_SPEED), &settings.camera_speed, 1);
    change |= toggle(FIRST + 2, 2, phrase(SAY_INVERT), &settings.invert_camera);
    change |= toggle(FIRST + 3, 3, phrase(SAY_SWAP), &settings.swap_sticks);
    change |= toggle(FIRST + 4, 4, phrase(SAY_VIBRATION), &gamepad_vibration);
    if (change)
        controls_save();
    if (line_button(FIRST + 5, 5, phrase(SAY_KEYBOARD), NULL))
        show(TAB_CONTROLS, PAGE_KEYS);
    else if (line_button(FIRST + 6, 6, phrase(SAY_CONTROLLER), NULL))
        show(TAB_CONTROLS, PAGE_BUTTONS);
}

static void draw_language_tab(void)
{
    static int language = -1;
    bool any = false;
    int step = 0;
    if (language < 0 || ui_focused() == 0)
        language = games_language();
    for (int i = 0; i < GAME_LANGUAGES; i++)
        any |= games_has_language(i);
    if (any)
        step = choice(FIRST, 0, phrase(SAY_GAME_LANGUAGE), game_language_names[language]);
    else
        draw_paragraph(FONT_TEXT, 19.0f, LEFT + 16, TOP + 26, WIDTH - 32, pale, phrase(SAY_LANGUAGE_LATER));
    for (int i = 0; step && i < GAME_LANGUAGES; i++) {
        language = (language + step + GAME_LANGUAGES) % GAME_LANGUAGES;
        if (games_has_language(language)) {
            games_set_language(language);
            break;
        }
    }
    if (choice(FIRST + 1, 1, phrase(SAY_LAUNCHER_LANGUAGE), phrases_speech == SPEECH_GERMAN ? "Deutsch" : "English")) {
        phrases_speech = phrases_speech == SPEECH_GERMAN ? SPEECH_ENGLISH : SPEECH_GERMAN;
        preferences_save();
    }
}

static void draw_about(void)
{
    static const phrase_t parts[] = {SAY_FAN_PROJECT, SAY_OWN_COPY, SAY_LICENCE, SAY_THANKS, SAY_MATERIAL};
    char text[600];
    float y = TOP + 38.0f;
    draw_text(FONT_TITLE, 30.0f, LEFT + 16, y, ALIGN_LEFT, cream, "Season Riders Recompiled");
    SDL_snprintf(text, sizeof text, phrase(SAY_VERSION), SR_VERSION);
    draw_text(FONT_TEXT, 18.0f, LEFT + WIDTH - 16, y, ALIGN_RIGHT, pale, text);
    y += 42.0f;
    for (size_t i = 0; i < SDL_arraysize(parts); i++)
        y += draw_paragraph(FONT_TEXT, 19.0f, LEFT + 16, y, WIDTH - 32, i ? cream : gold, phrase(parts[i])) + 9.0f;
    if (button(FIRST, (SDL_FRect){LEFT, BOTTOM - 40.0f, 250.0f, 40.0f}, phrase(SAY_SETTINGS_FOLDER), false)) {
        SDL_snprintf(text, sizeof text, "file:///%s", games_settings_folder());
        SDL_OpenURL(text);
    }
}

static void draw_quit_question(void)
{
    draw_text(FONT_TITLE, 28.0f, LEFT + 16, TOP + 30, ALIGN_LEFT, cream, phrase(SAY_QUIT_WHILE_READING));
    if (button(FIRST, (SDL_FRect){LEFT + 16, TOP + 70, 200, 46}, phrase(SAY_KEEP_READING), true))
        close_panel();
    if (button(FIRST + 1, (SDL_FRect){LEFT + 230, TOP + 70, 220, 46}, phrase(SAY_QUIT_ANYWAY), false))
        action = PANEL_QUIT;
}

static void draw_tabs(float seconds, bool calm)
{
    float x = LEFT + 18.0f, widths[TABS], total = 0.0f, amount = calm ? 1.0f : 1.0f - expf(-18.0f * seconds);
    char name[32];
    for (int i = 0; i < TABS; i++)
        total += widths[i] = draw_text_width(FONT_BOLD, 20.0f, phrase(tab_names[i]));
    const float space = (WIDTH - 36.0f - total) / (TABS - 1);
    for (int i = 0; i < TABS; i++) {
        SDL_FRect area = {x - space / 2, 118.0f, widths[i] + space, 46.0f};
        bool over = ui_over(area) && input.device == DEVICE_MOUSE;
        if (over && input.clicked && waiting < 0 && page != PAGE_QUIT)
            show((tab_t)i, PAGE_MAIN);
        if (i == (int)tab) {
            tab_x = tab_width == 0.0f ? x : tab_x + (x - tab_x) * amount;
            tab_width += (widths[i] - tab_width) * (tab_width == 0.0f ? 1.0f : amount);
        }
        draw_text(FONT_BOLD, 20.0f, x, 148.0f, ALIGN_LEFT, i == (int)tab ? gold : over ? cream : pale, phrase(tab_names[i]));
        x += widths[i] + space;
    }
    draw_box((SDL_FRect){LEFT, 166.0f, WIDTH, 1.0f}, 0, 0, line_color);
    draw_box((SDL_FRect){tab_x, 164.5f, tab_width, 3.0f}, 1.5f, 0, gold);
    if (input.device == DEVICE_PAD) {
        SDL_snprintf(name, sizeof name, "%s_left_shoulder", gamepad_family());
        draw_prompt(name, LEFT - 14.0f, 141.0f, 32.0f, 1.0f);
        SDL_snprintf(name, sizeof name, "%s_right_shoulder", gamepad_family());
        draw_prompt(name, LEFT + WIDTH + 14.0f, 141.0f, 32.0f, 1.0f);
    }
}

static bool draw_close(void)
{
    SDL_FRect area = {LEFT + WIDTH - 150.0f, BOTTOM - 40.0f, 150.0f, 40.0f};
    char name[32];
    bool pressed = button(CLOSE, area, phrase(SAY_CLOSE), false);
    if (input.device != DEVICE_MOUSE) {
        SDL_snprintf(name, sizeof name, input.device == DEVICE_PAD ? "%s_east" : "key_escape", gamepad_family());
        draw_prompt(name, area.x - 22.0f, area.y + 20.0f, 32.0f, 1.0f);
    }
    return pressed;
}

static void draw_frame(void)
{
    const char *picture;
    float strength;
    SDL_FRect frame = ui_frame(&strength);
    int id = ui_focused();
    if (strength < 0.02f || (id >= SECOND && id >= CLOSE - 2) || id == SECOND || frame.w < 260.0f)
        return;
    draw_box(frame, 4.0f, 0, draw_faded(gold, 0.13f * strength));
    draw_box(frame, 4.0f, 1.4f, draw_faded(gold, 0.85f * strength));
    if (ui_shows_button(&picture))
        draw_prompt(picture, frame.x - 17.0f, frame.y + frame.h / 2, 28.0f, strength);
}

static void draw_content(void)
{
    if (page == PAGE_QUIT)
        draw_quit_question();
    else if (page == PAGE_KEYS)
        draw_bindings(key_bindings, SDL_arraysize(key_bindings), false);
    else if (page == PAGE_BUTTONS)
        draw_bindings(button_bindings, SDL_arraysize(button_bindings), true);
    else if (tab == TAB_SAVES)
        draw_saves();
    else if (tab == TAB_DISC)
        draw_disc();
    else if (tab == TAB_PICTURE)
        draw_picture_tab();
    else if (tab == TAB_SOUND)
        draw_sound_tab();
    else if (tab == TAB_CONTROLS)
        draw_controls_tab();
    else if (tab == TAB_LANGUAGE)
        draw_language_tab();
    else
        draw_about();
}

static void go_back(void)
{
    if (page == PAGE_KEYS || page == PAGE_BUTTONS)
        show(TAB_CONTROLS, PAGE_MAIN);
    else if (page == PAGE_SOURCE && work.state == WORK_IDLE)
        show(TAB_DISC, PAGE_MAIN);
    else
        close_panel();
}

panel_action_t panel_draw(float seconds, bool calm)
{
    static const SDL_FRect area = {209.0f, 82.0f, 862.0f, 556.0f};
    action = PANEL_NOTHING;
    if (SDL_GetAtomicInt(&picked_ready)) {
        SDL_SetAtomicInt(&picked_ready, 0);
        panel_take_source(picked);
    }
    shown += ((open_now ? 1.0f : 0.0f) - shown) * (calm ? 1.0f : 1.0f - expf((open_now ? -17.0f : -24.0f) * seconds));
    if (shown < 0.01f)
        return action;
    draw_look(shown, 0.985f + 0.015f * shown);
    draw_shadow((SDL_FRect){area.x + 6, area.y + 14, area.w - 12, area.h - 6}, 26.0f, (SDL_FColor){0, 0, 0, 0.55f});
    draw_picture(&board, area, warm_white);
    if (waiting >= 0) {
        take_binding(page == PAGE_KEYS ? key_bindings : button_bindings, page == PAGE_BUTTONS, seconds);
        input.confirm = input.clicked = input.back = input.previous = input.next = false;
        input.x = input.y = input.turn = 0;
    }
    const input_t before = input;
    if (!open_now) {
        input.confirm = input.clicked = input.held = false;
        input.x = input.y = 0;
    }
    if (open_now) {
        if (input.clicked && !ui_over(area) && page != PAGE_QUIT)
            close_panel();
        else if (input.back)
            go_back();
        else if ((input.previous || input.next) && page != PAGE_QUIT)
            show((tab_t)((tab + (input.next ? 1 : TABS - 1)) % TABS), PAGE_MAIN);
    }
    ui_begin(LAYER_PANEL, seconds);
    draw_frame();
    if (page != PAGE_QUIT)
        draw_tabs(seconds, calm);
    draw_content();
    if (page != PAGE_QUIT && draw_close())
        close_panel();
    ui_end();
    input = before;
    draw_look(1.0f, 1.0f);
    if (action == PANEL_PLAY)
        close_panel();
    return action;
}
