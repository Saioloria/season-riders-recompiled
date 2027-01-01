#include "menu.h"

#include "book.h"
#include "column.h"
#include "games.h"
#include "parts.h"
#include "phrases.h"
#include "preferences.h"
#include "scene.h"
#include "spacing.h"
#include "pack_maker.h"
#include "ui.h"
#include "work.h"

#define SAID_TIME 9.0f
#define ASIDE 60.0f
#define HINT_LINE 680.0f
#define LOGO (SDL_FRect){COLUMN_LEFT - 3.0f, 52.0f, 296.0f, 58.0f}

static page_t page;
static int row;
static char said[256];
static float said_for;
static bool first = true;

bool menu_start(void)
{
    return parts_start();
}

page_t menu_page(void)
{
    return page;
}

int menu_row(void)
{
    return row;
}

static int entry_of(page_t from)
{
    static const int entries[] = {ENTRY_FIRST, ENTRY_SAVES, ENTRY_DISC, ENTRY_DISC, ENTRY_QUIT, ENTRY_SETTINGS};
    if ((from == PAGE_DISC || from == PAGE_SOURCE) && games[preferences.game].state == GAME_MISSING)
        return ENTRY_FIRST;
    return entries[from];
}

void menu_open(page_t wanted)
{
    if (wanted == PAGE_MAIN)
        ui_focus(LIST_COLUMN, entry_of(page));
    else if (wanted != page)
        ui_focus(LIST_COLUMN, wanted == PAGE_QUIT ? ENTRY_BACK : 0);
    if (wanted == PAGE_DISC || wanted == PAGE_SOURCE)
        column_look_for_drives();
    if (wanted == PAGE_SAVES)
        games_refresh();
    page = wanted;
    if (wanted == PAGE_SETTINGS)
        book_open();
    else
        ui_activate(LIST_COLUMN);
}

void menu_choose(int game)
{
    game = (game + GAMES) % GAMES;
    if (game == preferences.game)
        return;
    if (page == PAGE_MAIN && games[preferences.game].state == GAME_READ && work.game != preferences.game && ui_focused(LIST_COLUMN) == ENTRY_SAVES)
        ui_focus(LIST_COLUMN, ENTRY_FIRST);
    preferences.game = game;
    preferences_save();
    said_for = 0.0f;
    if (page != PAGE_MAIN)
        ui_focus(LIST_COLUMN, 0);
    if (page == PAGE_SOURCE)
        page = PAGE_DISC;
}

void menu_say(const char *text, const char *name)
{
    SDL_snprintf(said, sizeof said, text, name);
    said_for = SAID_TIME;
}

void menu_take_source(const char *path)
{
    maker_stop();
    if (work_start(path, preferences.game))
        menu_open(PAGE_MAIN);
    else if (work.state == WORK_FAILED)
        menu_open(PAGE_DISC);
    ui_focus(LIST_COLUMN, ENTRY_FIRST);
}

void menu_work_ended(bool ok)
{
    if (ok) {
        if (page == PAGE_DISC || page == PAGE_SOURCE)
            menu_open(PAGE_MAIN);
        ui_focus(LIST_COLUMN, ENTRY_FIRST);
    } else if (page != PAGE_SETTINGS) {
        preferences.game = work.game;
        menu_open(PAGE_DISC);
    }
}

static void go_back(void)
{
    if (page == PAGE_MAIN)
        ui_focus(LIST_COLUMN, ENTRY_QUIT);
    else if (page != PAGE_SETTINGS || !book_back())
        menu_open(PAGE_MAIN);
}

static void turn(int by)
{
    if (page == PAGE_SETTINGS)
        book_turn(by);
    else if (page != PAGE_QUIT)
        menu_choose(preferences.game + by);
}

static void draw_hints(float seconds, float opacity)
{
    static const char *const choose[] = {"key_enter", NULL}, *const south[] = {"south", NULL}, *const aside[] = {"key_arrow_left", "key_arrow_right"};
    static const char *const cross[] = {"dpad_horizontal", NULL}, *const letters[] = {"key_q", "key_e"}, *const shoulders[] = {"left_shoulder", "right_shoulder"};
    bool settings = page == PAGE_SETTINGS;
    float x = settings ? 432.0f : COLUMN_LEFT;
    said_for -= seconds;
    draw_fade(opacity);
    if (said_for > 0.0f) {
        draw_paragraph(FONT_TEXT, 17.0f, x, 672.0f, settings ? 760.0f : COLUMN_WIDTH, 17.0f * LINE_HEIGHT, parts_white, said);
        return;
    }
    x = parts_hint(x, HINT_LINE, choose, south, phrase(SAY_HINT_CHOOSE));
    if (settings) {
        x = parts_hint(x, HINT_LINE, aside, cross, phrase(SAY_HINT_CHANGE));
        parts_hint(x, HINT_LINE, letters, shoulders, phrase(SAY_HINT_PAGE));
    } else if (page != PAGE_QUIT) {
        parts_hint(x, HINT_LINE, aside, cross, phrase(SAY_HINT_GAME));
    }
}

menu_action_t menu_draw(float seconds, float opacity)
{
    const float away = scene_away();
    menu_action_t action = MENU_NOTHING;
    if (first)
        ui_focus(LIST_COLUMN, ENTRY_FIRST);
    first = false;
    if (!book_waits()) {
        int strip = page != PAGE_SETTINGS && input.device == DEVICE_MOUSE && input.clicked ? scene_strip(input.pointer) : -1;
        if (strip >= 0 && page != PAGE_QUIT)
            menu_choose(strip);
        if (input.back)
            go_back();
        else if (input.previous || input.next)
            turn(input.next ? 1 : -1);
    }
    if (page == PAGE_SETTINGS) {
        draw_move((1.0f - away) * STAGE_WIDTH);
        draw_fade(opacity);
        parts_stroke(draw_color("#7f9fdc", 1.0f));
        action = book_draw(seconds);
        ui_end();
        book_follow();
    } else {
        page_t shown = page;
        draw_move((1.0f - opacity) * (1.0f - opacity) * ASIDE - away * STAGE_WIDTH);
        draw_fade(opacity);
        parts_stroke(scene_color(preferences.game));
        parts_logo(LOGO);
        action = column_draw(shown, &row);
        ui_end();
        if (input.x && page != PAGE_QUIT)
            menu_choose(preferences.game + input.x);
    }
    draw_move(0.0f);
    draw_hints(seconds, opacity * (page == PAGE_SETTINGS ? away : 1.0f - away));
    draw_fade(1.0f);
    return action;
}
