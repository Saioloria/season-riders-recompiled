#include "start.h"

#include <string.h>
#include <windows.h>

#include "engine.h"
#include "engine_info.h"
#include "film.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "repeat.h"
#include "settings.h"
#include "view.h"

#define STEP 300
#define SETTLE 1000

typedef enum { OPEN_LIST, CHOOSE, LOAD, WAIT, DONE } stage_t;

static stage_t stage;
static DWORD last, world_since, logos_ended;
static bool in_game, fresh, asks_name, no_logos;

static uint32_t find_shown(uint32_t object, const char *window, const char *name)
{
    for (uint32_t i = 0; i < view_child_count(object); i++) {
        uint32_t child = view_child(object, i);
        if (!child || !view_active(child) || (view_is_view(child) && !view_visible(child)))
            continue;
        if (!strcmp(view_name(child), name) && !strcmp(view_name(object), window))
            return child;
        uint32_t found = find_shown(child, window, name);
        if (found)
            return found;
    }
    return 0;
}

static bool click(uint32_t root, const char *window, const char *name)
{
    uint32_t button = find_shown(root, window, name);
    if (!button || !view_enabled(button))
        return false;
    engine_click(button);
    return true;
}

static bool choose_row(uint32_t root)
{
    uint32_t list = find_shown(root, "LoadGameMenu", "TableView");
    return list && engine_choose_row(list, options.row > 1 ? (uint32_t)options.row - 1 : 0);
}

static void enter_world(bool in_world, DWORD now)
{
    if (!in_world)
        world_since = 0;
    else if (!world_since)
        world_since = now;
    else if (now - world_since > SETTLE) {
        log_line("start: the saved game is loaded");
        if (options.ride)
            engine_queue(REQUEST_MOUNT, "");
        stage = DONE;
    }
}

bool start_in_game(void)
{
    return in_game;
}

bool start_asks_name(void)
{
    return asks_name;
}

bool start_is_new(void)
{
    return in_game && fresh;
}

static bool is_open(uint32_t root, const char *name)
{
    uint32_t window = view_find(root, name);
    return window && view_is_started(window);
}

static void watch_game(uint32_t root)
{
    static const char *const outside[] = {"MainMenu", "NewGameMenu", "LoadGameMenu", "Loader"};
    bool now = root && view_find(root, "GameUI");
    for (size_t i = 0; now && i < sizeof outside / sizeof outside[0]; i++)
        now = !is_open(root, outside[i]);
    asks_name = root && is_open(root, "NewGameMenu");
    if (asks_name)
        fresh = true;
    else if (root && (is_open(root, "MainMenu") || is_open(root, "LoadGameMenu")))
        fresh = false;
    if (now != in_game)
        log_line("start: %s", now ? "in the game" : "outside the game");
    if (options.repeatable && now && !in_game)
        repeat_from_here();
    in_game = now;
}

bool start_shows_logos(void)
{
    uint32_t root = engine_info.engine_object ? MEM32(engine_info.engine_object) : 0;
    if (options.original || !root)
        return false;
    return view_find(root, "Intro") || (no_logos && film_ticks() - logos_ended < SETTLE);
}

bool start_end_logos(void)
{
    if (!start_shows_logos())
        return false;
    if (!no_logos)
        logos_ended = film_ticks();
    no_logos = true;
    return true;
}

void start_skip_logos(void)
{
    static bool over;
    uint32_t root = engine_info.engine_object ? MEM32(engine_info.engine_object) : 0;
    if (over || !root || options.original || (!options.load && !options.new_game && !settings.skip_logos && !no_logos) || !view_find(root, "MainMenu"))
        return;
    over = true;
    uint32_t intro = view_find(root, "Intro"), last_logo = intro ? view_find(intro, "StarStableLogo") : 0;
    if (!last_logo)
        return;
    engine_run_script(last_logo, "this.RunScript(\"ActionStopPost\");");
    log_line("start: the logos are skipped");
}

void start_update(bool in_world)
{
    DWORD now = film_ticks();
    uint32_t root = engine_info.engine_object ? MEM32(engine_info.engine_object) : 0;
    watch_game(root);
    if ((!options.load && !options.new_game) || stage == DONE || !root || now - last < STEP)
        return;
    last = now;
    if (options.new_game) {
        if (!view_find(root, "Intro") && click(root, "MainMenu", "NewGame")) {
            log_line("start: a new game");
            stage = DONE;
        }
        return;
    }
    if (stage == OPEN_LIST && !view_find(root, "Intro") && click(root, "MainMenu", "LoadGame"))
        stage = CHOOSE;
    else if (stage == CHOOSE && choose_row(root))
        stage = LOAD;
    else if (stage == LOAD && click(root, "LoadGameMenu", "LoadSelected"))
        stage = WAIT;
    else if (stage == WAIT)
        enter_world(in_world, now);
}
