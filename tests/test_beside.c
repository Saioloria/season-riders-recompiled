#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "beside.h"
#include "options.h"

static char root[600];
static int failures;

static void expect(const char *what, bool right)
{
    if (!right)
        printf("wrong: %s\n", what);
    failures += !right;
}

static const char *at(const char *name)
{
    static char path[700];
    SDL_snprintf(path, sizeof path, "%s/%s", root, name);
    return path;
}

static bool start(const char *name)
{
    options.user[0] = 0;
    return beside_start(at(name));
}

static bool lies_in(const char *name)
{
    char path[700];
    SDL_snprintf(path, sizeof path, "%s/" BESIDE_FOLDER, at(name));
    return !strcmp(options.user, path);
}

static void leave_settings(const char *name)
{
    char path[700];
    SDL_snprintf(path, sizeof path, "%s/" BESIDE_FOLDER "/controls.ini", at(name));
    SDL_SaveFile(path, "[game]\n", 7);
}

static void try_place(const char *what, const char *from, const char *place)
{
    SDL_CreateDirectory(at(from));
    SDL_CreateDirectory(at(place));
    expect(what, !start(from) && beside_is_possible() && beside_turn(true));
    leave_settings(place);
    expect(what, start(from) && lies_in(place));
}

int main(int argc, char **argv)
{
    char stamp[32], other[700];
    if (argc < 2)
        return 2;
    SDL_snprintf(stamp, sizeof stamp, "/%llu", (unsigned long long)SDL_GetPerformanceCounter());
    SDL_snprintf(root, sizeof root, "%s%s", argv[1], stamp);
    SDL_CreateDirectory(at("program"));
    SDL_UnsetEnvironmentVariable(SDL_GetEnvironment(), "APPIMAGE");
    expect("the usual places count at first", !start("program") && beside_is_possible() && !beside_is_on() && !options.user[0]);
    expect("nothing lies beside the program yet", !beside_other_saves(other, sizeof other));
    expect("switching on counts from the next start", beside_turn(true) && beside_is_on() && !beside_is_used());
    leave_settings("program");
    expect("everything lies beside the program", start("program") && beside_is_used() && lies_in("program"));
    expect("switching off counts from the next start", beside_turn(false) && !beside_is_on() && beside_is_used());
    expect("the usual places count again", !start("program") && !options.user[0]);
    expect("saves beside the program are still found", beside_other_saves(other, sizeof other) && strstr(other, BESIDE_FOLDER));
    expect("switching on again takes the old folder", beside_turn(true) && start("program") && lies_in("program"));
    try_place("a Mac has the folder beside the app", "apps/Some App.app/Contents/Resources", "apps");
    SDL_CreateDirectory(at("AppTranslocation/1/Some App.app/Contents/Resources"));
    expect("not where macOS puts a fresh download", !start("AppTranslocation/1/Some App.app/Contents/Resources") && !beside_is_possible());
    SDL_CreateDirectory(at("images"));
    SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "APPIMAGE", at("images/Some.AppImage"), true);
    try_place("Linux has the folder beside the AppImage", "mounted", "images");
    printf(failures ? "%d wrong\n" : "beside the program: all right\n", failures);
    return failures != 0;
}
