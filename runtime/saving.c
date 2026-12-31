#include "saving.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#include "system.h"

#include "engine.h"
#include "engine_info.h"
#include "film.h"
#include "focus.h"
#include "hud.h"
#include "log.h"
#include "native32.h"
#include "notice.h"
#include "options.h"
#include "pad_state.h"
#include "pages.h"
#include "settings.h"
#include "view.h"

#define SCRIPT "/Mission.SaveHack();"
#define NAME_SCRIPT "sys.ClearReplacementStrings(); sys.AddPlayerReplacementString(\"%s\");"
#define FOLDER FOLDER_MARK "SaveGame" FOLDER_MARK
#define ENDING ".sav"
#define OWN_PLACE " (auto)"
#define KEPT_IN "Backup"
#define KEPT_NAME " before the last save.sav"
#define INTERVAL (5 * 60 * 1000)
#define TEST_INTERVAL 12000
#define ARRIVED 10000
#define CALM 2000
#define LOOK 500

static bool by_itself;
static char rider[128];
static DWORD last;

static bool runs(const char *window)
{
    uint32_t object = engine_find(window);
    return object && view_is_started(object);
}

bool saving_possible(void)
{
    return engine_info.run_script && engine_find("global/Player") && engine_find("/Mission") && !engine_in_competition() &&
           !runs("global/RaceResultWindow");
}

bool saving_has_games(void)
{
    uint32_t menu = engine_info.engine_object ? view_find(MEM32(engine_info.engine_object), "LoadGameMenu") : 0, list = menu ? view_find(menu, "TableView") : 0;
    return list && engine_row_count(list);
}

static void save(void)
{
    LARGE_INTEGER before, after, second;
    QueryPerformanceFrequency(&second);
    QueryPerformanceCounter(&before);
    engine_run_script(MEM32(engine_info.engine_object), SCRIPT);
    QueryPerformanceCounter(&after);
    hud_reason("the game is saved");
    log_line("saved%s in %.1f ms", by_itself ? " by itself" : "", (double)(after.QuadPart - before.QuadPart) * 1000.0 / (double)second.QuadPart);
}

bool saving_now(void)
{
    if (!saving_possible())
        return false;
    save();
    last = film_ticks();
    return true;
}

const char *saving_path(const char *path, char *changed, size_t size)
{
    const char *name = strstr(path, FOLDER), *ending = strrchr(path, '.');
    size_t own = strlen(OWN_PLACE);
    if (options.original || !name || !ending || _stricmp(ending, ENDING))
        return path;
    size_t length = (size_t)(ending - path);
    if (length > own && !_strnicmp(path + length - own, OWN_PLACE, own))
        length -= own;
    int written = snprintf(changed, size, "%.*s%s" ENDING, (int)length, path, by_itself ? OWN_PLACE : "");
    return written > 0 && (size_t)written < size ? changed : path;
}

void saving_keep_before(const char *path)
{
    char kept[MAX_PATH];
    const char *name = strstr(path, FOLDER), *ending = strrchr(path, '.');
    if (options.original || !name || !ending || _stricmp(ending, ENDING))
        return;
    int folder = (int)(name - path + strlen(FOLDER));
    if (snprintf(kept, sizeof kept, "%.*s" KEPT_IN, folder, path) >= (int)sizeof kept)
        return;
    SDL_CreateDirectory(kept);
    if (snprintf(kept, sizeof kept, "%.*s" KEPT_IN FOLDER_MARK "%.*s" KEPT_NAME, folder, path, (int)(ending - path) - folder, path + folder) < (int)sizeof kept)
        SDL_CopyFile(path, kept);
}

void saving_was_read(const char *path)
{
    const char *name = strstr(path, FOLDER), *end = strrchr(path, '.');
    size_t own = strlen(OWN_PLACE);
    if (options.original || !name || !end)
        return;
    rider[0] = 0;
    if ((name += strlen(FOLDER)) + own >= end || _strnicmp(end - own, OWN_PLACE, own))
        return;
    strncpy_s(rider, sizeof rider, name, (size_t)(end - own - name));
}

static void correct_name(void)
{
    char script[sizeof rider + sizeof NAME_SCRIPT];
    if (!rider[0] || strchr(rider, '"'))
        return;
    snprintf(script, sizeof script, NAME_SCRIPT, rider);
    engine_run_script(MEM32(engine_info.engine_object), script);
    rider[0] = 0;
}

static bool is_quiet(void)
{
    bool jumps = pad_state_riding() && pad_state.jumping;
    return !jumps && !pages_open() && !focus_fills_screen() && !MEM32(engine_info.modal_window) && saving_possible();
}

void saving_update(bool in_world)
{
    static DWORD calm_since, looked;
    static bool was_in_world;
    DWORD now = film_ticks(), interval = options.seconds ? TEST_INTERVAL : INTERVAL;
    if (in_world && !was_in_world && (!last || now - last > interval - ARRIVED))
        last = now - interval + ARRIVED;
    was_in_world = in_world;
    if (in_world)
        correct_name();
    if (!in_world || options.original || !settings.autosave) {
        calm_since = 0;
        return;
    }
    if (now - last < interval || now - looked < LOOK)
        return;
    looked = now;
    if (!is_quiet()) {
        calm_since = 0;
        return;
    }
    if (!calm_since)
        calm_since = now;
    if (now - calm_since < CALM)
        return;
    by_itself = true;
    save();
    by_itself = false;
    notice_saved_by_itself();
    last = now;
    calm_since = 0;
}
