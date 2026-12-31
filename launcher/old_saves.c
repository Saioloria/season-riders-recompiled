#include "old_saves.h"

#include <SDL3/SDL.h>
#include <string.h>

#include "beside.h"
#include "games.h"
#include "log.h"
#include "options.h"
#include "platform.h"

#define PLACES 26
#define PATH 1024
#define LARGEST (32 << 20)
#define ANY "*"
#define PREFIX_USER "/drive_c/users/*/AppData/Local"
#define PREFIX_USER_OF_XP "/drive_c/users/*/Local Settings/Application Data"

typedef enum { LOOK_RESTS, LOOK_RUNS, LOOK_ENDED } look_state_t;

typedef struct {
    char title[64], folder[512];
    char files[OLD_SAVES][PATH];
    int count;
} old_game_t;

typedef struct {
    old_game_t *games;
    char path[PATH];
    const char *rest;
} way_t;

static const char *const prefixes[] = {
    "/.wine",
    "/.cxoffice/*",
    "/.PlayOnLinux/wineprefix/*",
    "/.local/share/Steam/steamapps/compatdata/*/pfx",
    "/.var/app/com.valvesoftware.Steam/.local/share/Steam/steamapps/compatdata/*/pfx",
    "/.local/share/bottles/bottles/*",
    "/.var/app/com.usebottles.bottles/data/bottles/bottles/*",
    "/Games/*",
    "/Games/Heroic/Prefixes/*",
    "/Games/Heroic/Prefixes/default/*",
    "/Games/Heroic/Prefixes/default/*/pfx",
    "/Library/Application Support/CrossOver/Bottles/*",
    "/Library/PlayOnMac/wineprefix/*",
};
static const char *const windows_folders[] = {
    "/Users/*/AppData/Local",
    "/Windows.old/Users/*/AppData/Local",
    "/Documents and Settings/*/Local Settings/Application Data",
    "/Windows.old/Documents and Settings/*/Local Settings/Application Data",
};
static old_game_t looked[GAMES], found[GAMES];
static SDL_AtomicInt state;
static SDL_Thread *worker;
static bool again;

static bool same_file(const char *one, const char *other)
{
    SDL_PathInfo first, second;
    size_t size_of_one = 0, size_of_other = 0;
    if (!SDL_GetPathInfo(one, &first) || !SDL_GetPathInfo(other, &second) || first.size != second.size || first.size > LARGEST)
        return false;
    void *a = SDL_LoadFile(one, &size_of_one), *b = SDL_LoadFile(other, &size_of_other);
    bool same = a && b && size_of_one == size_of_other && !memcmp(a, b, size_of_one);
    SDL_free(a);
    SDL_free(b);
    return same;
}

static bool is_known(const old_game_t *game, const char *path)
{
    int count = 0;
    char own[PATH];
    char **names = SDL_GlobDirectory(game->folder, "*.sav", SDL_GLOB_CASEINSENSITIVE, &count);
    bool known = false;
    for (int i = 0; names && i < count && !known; i++) {
        SDL_snprintf(own, sizeof own, "%s/%s", game->folder, names[i]);
        known = same_file(own, path);
    }
    SDL_free(names);
    for (int i = 0; i < game->count && !known; i++)
        known = same_file(game->files[i], path);
    return known;
}

static void take_folder(old_game_t *game, const char *local)
{
    int count = 0;
    char folder[PATH], path[PATH];
    if (!game->title[0] || SDL_snprintf(folder, sizeof folder, "%s/%s/SaveGame", local, game->title) >= (int)sizeof folder || !SDL_strcasecmp(folder, game->folder))
        return;
    char **names = SDL_GetPathInfo(folder, NULL) ? SDL_GlobDirectory(folder, "*.sav", SDL_GLOB_CASEINSENSITIVE, &count) : NULL;
    for (int i = 0; names && i < count && game->count < OLD_SAVES; i++) {
        if (strpbrk(names[i], "/\\") || SDL_snprintf(path, sizeof path, "%s/%s", folder, names[i]) >= (int)sizeof path || is_known(game, path))
            continue;
        SDL_strlcpy(game->files[game->count++], path, PATH);
    }
    SDL_free(names);
}

static void go(way_t way);

static SDL_EnumerationResult SDLCALL go_into(void *data, const char *folder, const char *name)
{
    way_t way = *(const way_t *)data;
    (void)folder;
    size_t length = strlen(way.path);
    if (SDL_snprintf(way.path + length, sizeof way.path - length, "/%s", name) < (int)(sizeof way.path - length))
        go(way);
    return SDL_ENUM_CONTINUE;
}

static void go(way_t way)
{
    SDL_PathInfo info;
    const char *any = strstr(way.rest, "/" ANY);
    size_t length = strlen(way.path), part = any ? (size_t)(any - way.rest) : strlen(way.rest);
    if (length + part >= sizeof way.path)
        return;
    SDL_strlcpy(way.path + length, way.rest, part + 1);
    if (!SDL_GetPathInfo(way.path, &info) || info.type != SDL_PATHTYPE_DIRECTORY)
        return;
    if (any) {
        way.rest = any + strlen("/" ANY);
        SDL_EnumerateDirectory(way.path, go_into, &way);
        return;
    }
    for (int i = 0; i < GAMES; i++)
        take_folder(&way.games[i], way.path);
}

static void look_in(const char *place, const char *folders, const char *user)
{
    char all[PATH];
    way_t way = {.games = looked, .rest = all};
    SDL_snprintf(all, sizeof all, "%s%s", folders, user);
    SDL_strlcpy(way.path, place, sizeof way.path);
    go(way);
}

static int SDLCALL look(void *unused)
{
    static char places[PLACES][512];
    int count = 0;
    (void)unused;
    char other[PATH];
    if (options.seconds && options.user[0] && !beside_is_used())
        SDL_snprintf(places[count++], sizeof places[0], "%s/old", options.user);
    else
        count = platform_old_places(places, PLACES);
    for (int i = 0; i < count; i++) {
        for (size_t k = 0; k < SDL_arraysize(prefixes); k++) {
            look_in(places[i], prefixes[k], PREFIX_USER);
            look_in(places[i], prefixes[k], PREFIX_USER_OF_XP);
        }
        for (size_t k = 0; k < SDL_arraysize(windows_folders); k++)
            look_in(places[i], windows_folders[k], "");
    }
    if (beside_other_saves(other, sizeof other))
        look_in(other, "", "");
    for (int i = 0; i < GAMES; i++)
        if (looked[i].count)
            log_line("%d old saves for %s", looked[i].count, games[i].id);
    SDL_SetAtomicInt(&state, LOOK_ENDED);
    return 0;
}

static void take_result(void)
{
    if (SDL_GetAtomicInt(&state) != LOOK_ENDED)
        return;
    SDL_WaitThread(worker, NULL);
    worker = NULL;
    memcpy(found, looked, sizeof found);
    SDL_SetAtomicInt(&state, LOOK_RESTS);
    if (again)
        old_saves_look();
}

void old_saves_look(void)
{
    again = SDL_GetAtomicInt(&state) != LOOK_RESTS;
    if (again)
        return;
    memset(looked, 0, sizeof looked);
    for (int i = 0; i < GAMES; i++) {
        SDL_strlcpy(looked[i].title, games[i].title, sizeof looked[i].title);
        SDL_strlcpy(looked[i].folder, games[i].saves_folder, sizeof looked[i].folder);
    }
    SDL_SetAtomicInt(&state, LOOK_RUNS);
    worker = SDL_CreateThread(look, "old saves", NULL);
    if (!worker)
        SDL_SetAtomicInt(&state, LOOK_RESTS);
}

void old_saves_finish(void)
{
    while (worker) {
        SDL_Delay(1);
        take_result();
    }
}

int old_saves_found(int game)
{
    take_result();
    return found[game].count;
}

int old_saves_files(int game, const char *files[OLD_SAVES])
{
    for (int i = 0; i < found[game].count; i++)
        files[i] = found[game].files[i];
    return found[game].count;
}
