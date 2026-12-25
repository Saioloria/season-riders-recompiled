#include "options.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "engine_info.h"

options_t options;

static bool take_path(const char *text, char *out)
{
    DWORD length = GetFullPathNameA(text, MAX_PATH, out, NULL);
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
    fputs("usage: season-riders --game FOLDER [--user FOLDER] [--windowed] [--log FILE] [--seconds N [--shot FILE] [--disc FOLDER]]\n"
          "  --game      unpacked game, for example orig\\autumn\n"
          "  --user      folder for saved games instead of the local application data\n"
          "  --windowed  start in a window\n"
          "  --log       write the log to a file\n"
          "  --seconds   test run on a hidden desktop: no sound, no real mouse or keyboard, stops after N seconds\n"
          "  --shot      picture of the window at the end of a test run, as BMP\n"
          "  --disc      files of the game's disc, shown to a test run as a CD drive\n"
          "  --version   print the version\n",
          stderr);
}

bool options_parse(int argc, char **argv)
{
    for (int i = 1; i < argc; i++) {
        const char *name = argv[i];
        const char *value = i + 1 < argc ? argv[i + 1] : NULL;
        if (!strcmp(name, "--help"))
            return false;
        if (!strcmp(name, "--version")) {
            options.version = true;
        } else if (!strcmp(name, "--windowed")) {
            options.windowed = true;
        } else if (value && !strcmp(name, "--game")) {
            if (!take_path(value, options.game))
                return false;
            i++;
        } else if (value && !strcmp(name, "--user")) {
            if (!take_path(value, options.user))
                return false;
            i++;
        } else if (value && !strcmp(name, "--log")) {
            if (!take_path(value, options.log))
                return false;
            i++;
        } else if (value && !strcmp(name, "--shot")) {
            if (!take_path(value, options.shot))
                return false;
            i++;
        } else if (value && !strcmp(name, "--disc")) {
            if (!take_path(value, options.disc))
                return false;
            i++;
        } else if (value && !strcmp(name, "--seconds")) {
            options.seconds = strtoul(value, NULL, 10);
            i++;
        } else {
            fprintf(stderr, "unknown option or missing value: %s\n", name);
            return false;
        }
    }
    if (options.version)
        return true;
    if (options.disc[0] && !options.seconds) {
        fputs("--disc works only in a test run\n", stderr);
        return false;
    }
    if (!options.game[0]) {
        fputs("--game is missing\n", stderr);
        return false;
    }
    int length = snprintf(options.exe, sizeof options.exe, "%s\\%s", options.game, engine_info.exe_name);
    if (length < 0 || length >= (int)sizeof options.exe) {
        fputs("the path of the game folder is too long\n", stderr);
        return false;
    }
    return true;
}
