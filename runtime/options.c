#include "options.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MEASURE_SECONDS 600

options_t options;

static bool take_path(const char *text, char *out)
{
#ifdef _WIN32
    DWORD length = GetFullPathNameA(text, MAX_PATH, out, NULL);
#else
    char *here = text[0] == '/' ? NULL : SDL_GetCurrentDirectory();
    DWORD length = (DWORD)snprintf(out, MAX_PATH, "%s%s", here ? here : "", text);
    SDL_free(here);
#endif
    if (length == 0 || length >= MAX_PATH) {
        fprintf(stderr, "bad path: %s\n", text);
        return false;
    }
    while (length > 3 && (out[length - 1] == '\\' || out[length - 1] == '/'))
        out[--length] = 0;
    return true;
}

void options_usage(void)
{
    fputs("usage: season-riders --game FOLDER [--user FOLDER] [--windowed] [--size WIDTHxHEIGHT] [--original] [--load [--row N] | --new] [--ride] [--log FILE]\n"
          "       [--seconds N [--script FILE] [--shots FOLDER] [--disc FOLDER] [--sound FILE] [--verify] [--frame-rate N]]\n"
          "  --game      unpacked game, for example orig\\autumn\n"
          "  --user      folder for saved games instead of the local application data\n"
          "  --windowed  start in a window instead of fullscreen, Alt and Enter change between them\n"
          "  --size      size of the window's inside, such as 1280x720\n"
          "  --load      load the first saved game by itself\n"
          "  --new       start a new game by itself\n"
          "  --row       with --load, the line of the list of saved games to load, 1 is the first\n"
          "  --first-start  ask how to play, also in a test run\n"
          "  --ride      F9 sits on the horse, to try riding. With --load it happens by itself\n"
          "  --original  use the game's own code instead of our faster versions\n"
          "  --log       write the log to a file\n"
          "  --seconds   test run on a hidden desktop: no sound, no real mouse or keyboard, stops after N seconds\n"
          "  --script    what to do in a test run, see docs/development.md\n"
          "  --shots     folder for the pictures of a test run\n"
          "  --disc      files of the game's disc, shown to a test run as a CD drive\n"
          "  --sound     file for everything a test run would play, as raw numbers of 32 bits\n"
          "  --watch     file for camera, sticks and touchpads of every picture\n"
          "  --verify    run both versions in a test run and compare the results\n"
          "  --frame-rate  frames a second of a test run, 60 without it\n"
          "  --display-input  a test run reads mouse and keyboard of its hidden display instead of the script\n"
          "  --version   print the version\n",
          stderr);
}

typedef struct {
    const char *name;
    char *value;
    bool test_only;
} path_option_t;

bool options_parse(int argc, char **argv)
{
    const path_option_t paths[] = {
        {"--game", options.game, false}, {"--code", options.code, false}, {"--user", options.user, false},     {"--log", options.log, false},
        {"--shots", options.shots, true}, {"--script", options.script, true}, {"--disc", options.disc, true},
        {"--watch", options.watch, false},
        {"--sound", options.sound, true},
    };
    const char *test_option = NULL;
    for (int i = 1; i < argc; i++) {
        const char *name = argv[i];
        const char *value = i + 1 < argc ? argv[i + 1] : NULL;
        const path_option_t *path = NULL;
        for (size_t k = 0; k < sizeof paths / sizeof paths[0]; k++)
            if (!strcmp(name, paths[k].name))
                path = &paths[k];
        if (!strcmp(name, "--help"))
            return false;
        if (!strcmp(name, "--version")) {
            options.version = true;
        } else if (!strcmp(name, "--windowed")) {
            options.windowed = true;
        } else if (!strcmp(name, "--original")) {
            options.original = true;
        } else if (!strcmp(name, "--load")) {
            options.load = true;
        } else if (!strcmp(name, "--new")) {
            options.new_game = true;
        } else if (!strcmp(name, "--first-start")) {
            options.first_start = true;
        } else if (!strcmp(name, "--measure")) {
            options.measure = true;
            options.seconds = MEASURE_SECONDS;
        } else if (!strcmp(name, "--ride")) {
            options.ride = true;
        } else if (!strcmp(name, "--verify")) {
            options.verify = true;
            test_option = name;
        } else if (!strcmp(name, "--display-input")) {
            options.display_input = true;
            test_option = name;
        } else if (!strcmp(name, "--trace-graphics")) {
            options.trace = true;
            test_option = name;
        } else if (!strcmp(name, "--real-pace")) {
            options.real_pace = true;
            test_option = name;
        } else if (!strcmp(name, "--speed")) {
            options.speed = true;
            test_option = name;
        } else if (!strcmp(name, "--repeatable")) {
            options.repeatable = true;
            test_option = name;
        } else if (value && !strcmp(name, "--seconds")) {
            options.seconds = strtoul(value, NULL, 10);
            i++;
        } else if (value && !strcmp(name, "--as-if")) {
            if (sscanf(value, "%f,%f", &options.card_times, &options.processor_times) != 2) {
                fprintf(stderr, "bad value: %s, it looks like 4,1\n", value);
                return false;
            }
            test_option = name;
            i++;
        } else if (value && !strcmp(name, "--row")) {
            options.row = atoi(value);
            i++;
        } else if (value && !strcmp(name, "--frame-rate")) {
            options.frame_rate = strtoul(value, NULL, 10);
            test_option = name;
            i++;
        } else if (value && !strcmp(name, "--cold-shaders")) {
            options.cold_shaders = strtoul(value, NULL, 10);
            test_option = name;
            i++;
        } else if (value && !strcmp(name, "--size")) {
            if (sscanf(value, "%dx%d", &options.width, &options.height) != 2 || options.width < 320 ||
                options.height < 240) {
                fprintf(stderr, "bad size: %s, it looks like 1280x720\n", value);
                return false;
            }
            i++;
        } else if (value && path) {
            if (!take_path(value, path->value))
                return false;
            if (path->test_only)
                test_option = name;
            i++;
        } else {
            fprintf(stderr, "unknown option or missing value: %s\n", name);
            return false;
        }
    }
    if (options.version)
        return true;
    if (test_option && !options.seconds) {
        fprintf(stderr, "%s works only in a test run\n", test_option);
        return false;
    }
    if (options.measure && (!options.shots[0] || !options.height)) {
        fputs("--measure needs --shots and --size\n", stderr);
        return false;
    }
    options.simulated = options.seconds && !options.display_input;
    if (!options.game[0]) {
        fputs("--game is missing\n", stderr);
        return false;
    }
    return true;
}

bool options_find_executable(const char *name)
{
    int length = snprintf(options.exe, sizeof options.exe, "%s" FOLDER_MARK "%s", options.game, name);
    if (length < 0 || length >= (int)sizeof options.exe) {
        fputs("the path of the game folder is too long\n", stderr);
        return false;
    }
    return true;
}
