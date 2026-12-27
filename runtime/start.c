#include "start.h"

#include <string.h>
#include <windows.h>

#include "engine.h"
#include "engine_info.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "settings.h"
#include "view.h"

#define STEP 300
#define SETTLE 1000

typedef enum { OPEN_LIST, CHOOSE, LOAD, WAIT, DONE } stage_t;

static stage_t stage;
static DWORD last, world_since;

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

void start_skip_logos(void)
{
    static bool over;
    uint32_t root = engine_info.engine_object ? MEM32(engine_info.engine_object) : 0;
    if (over || !root || options.original || (!options.load && !options.new_game && !settings.skip_logos) || !view_find(root, "MainMenu"))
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
    DWORD now = GetTickCount();
    uint32_t root = engine_info.engine_object ? MEM32(engine_info.engine_object) : 0;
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
