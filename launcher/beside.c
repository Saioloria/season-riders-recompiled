#include "beside.h"

#include <SDL3/SDL.h>
#include <string.h>

#include "games.h"
#include "log.h"
#include "options.h"
#include "platform.h"

#define PATH 1024
#define OFF "off.txt"
#define OFF_TEXT "Season Riders does not use this folder. Delete this file, and it does again.\n"
#define TRIAL "season-riders-trial.tmp"
#define BUNDLE ".app/"
#define PASSING_PLACE "/AppTranslocation/"

static char folder[PATH];
static bool possible, used;

static bool there(const char *name)
{
    char path[PATH + 32];
    SDL_snprintf(path, sizeof path, "%s/%s", folder, name);
    return SDL_GetPathInfo(path, NULL);
}

static bool can_write(const char *place)
{
    char path[PATH];
    SDL_snprintf(path, sizeof path, "%s/" TRIAL, place);
    return SDL_SaveFile(path, "", 0) && SDL_RemovePath(path);
}

static bool find_place(const char *root, char *place, size_t size)
{
    const char *image = SDL_getenv("APPIMAGE");
    bool file = image && image[0];
    SDL_strlcpy(place, file ? image : root, size);
    char *bundle = strstr(place, BUNDLE);
    if (bundle)
        bundle[strlen(BUNDLE) - 1] = 0;
    char *name = file || bundle ? strrchr(place, '/') : NULL;
    if (name)
        *name = 0;
    return place[0] && !strstr(place, PASSING_PLACE) && can_write(place);
}

static void take_settings(void)
{
    static const char *const names[] = {"controls.ini", "launcher.ini"};
    char usual[PATH], from[PATH + 32], to[PATH + 32];
    if (there(names[0]) || there(names[1]) || !games_usual_settings(usual, sizeof usual))
        return;
    for (size_t i = 0; i < SDL_arraysize(names); i++) {
        SDL_snprintf(from, sizeof from, "%s/%s", usual, names[i]);
        SDL_snprintf(to, sizeof to, "%s/%s", folder, names[i]);
        if (SDL_GetPathInfo(from, NULL))
            SDL_CopyFile(from, to);
    }
}

bool beside_start(const char *root)
{
    char place[PATH];
    possible = used = false;
    if (!find_place(root, place, sizeof place))
        return false;
    SDL_snprintf(folder, sizeof folder, "%s/" BESIDE_FOLDER, place);
    possible = strlen(folder) < sizeof options.user;
    used = possible && beside_is_on();
    if (!used)
        return false;
    take_settings();
    SDL_strlcpy(options.user, folder, sizeof options.user);
    return true;
}

bool beside_is_possible(void)
{
    return possible;
}

bool beside_is_used(void)
{
    return used;
}

bool beside_is_on(void)
{
    return SDL_GetPathInfo(folder, NULL) && !there(OFF);
}

bool beside_turn(bool on)
{
    char path[PATH + 32];
    SDL_snprintf(path, sizeof path, "%s/" OFF, folder);
    bool ok = on ? SDL_CreateDirectory(folder) && (!there(OFF) || SDL_RemovePath(path)) : SDL_SaveFile(path, OFF_TEXT, strlen(OFF_TEXT));
    log_line("everything beside the program: %s from the next start%s", on ? "on" : "off", ok ? "" : ", but the folder cannot be changed");
    return ok;
}

bool beside_other_saves(char *place, size_t size)
{
    if (used)
        return platform_saves_folder(place, size);
    SDL_strlcpy(place, folder, size);
    return possible && SDL_GetPathInfo(folder, NULL);
}
