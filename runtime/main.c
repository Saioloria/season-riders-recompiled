#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "api.h"
#include "code.h"
#include "controls.h"
#include "discord.h"
#include "engine_info.h"
#include "hash.h"
#include "log.h"
#include "machine.h"
#include "measure.h"
#include "options.h"
#include "test_run.h"

recomp_func_t recomp_lookup_manual(uint32_t address)
{
    (void)address;
    return NULL;
}

static int fail(const char *format, ...)
{
    char text[1024];
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(text, sizeof text, format, arguments);
    va_end(arguments);
    log_line("%s", text);
    if (!options.seconds)
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Season Riders Recompiled", text, NULL);
    return 1;
}

static bool is_expected_executable(void)
{
    uint8_t digest[32];
    return hash_file(options.exe, digest) && !memcmp(digest, engine_info.exe_sha256, sizeof digest);
}

int main(int argc, char **argv)
{
    if (!options_parse(argc, argv)) {
        options_usage();
        return 2;
    }
    if (options.code[0] && !code_load(options.code))
        return fail("%s does not fit this program. Read the disc again in the launcher", options.code);
    if (!engine_info.engine)
        return fail("The launcher starts this program");
    if (options.version) {
        printf("Season Riders Recompiled " SR_VERSION " (%s, %s)\n", engine_info.engine, engine_info.form);
        return 0;
    }
    if (!options_find_executable(engine_info.exe_name))
        return 2;
    int code = 0;
    if (options.seconds && !machine_hide(&code))
        return code;
    if (!SDL_GetPathInfo(options.exe, NULL))
        return fail("%s is missing. Unpack the game first", options.exe);
    if (!machine_reserve())
        return fail("Cannot reserve the memory of the game for %s", options.exe);
    if (options.log[0] && !log_open(options.log))
        return 1;
    int sdl = SDL_GetVersion();
    log_line("Season Riders Recompiled " SR_VERSION ", %s, %s form, SDL %d.%d.%d", engine_info.engine,
             engine_info.form, SDL_VERSIONNUM_MAJOR(sdl), SDL_VERSIONNUM_MINOR(sdl), SDL_VERSIONNUM_MICRO(sdl));
    if (!is_expected_executable())
        return fail("%s is not the executable this program was made from (%s, %s form)", options.exe,
                    engine_info.engine, engine_info.form);
    if (options.user[0] && !SDL_CreateDirectory(options.user))
        return fail("Cannot create %s", options.user);
    controls_load();
    const char *problem = machine_load();
    if (problem)
        return fail("%s", problem);
    if (options.windowed || !options.original) {
        if (!engine_info.fullscreen)
            return fail("--windowed is not known for engine %s", engine_info.engine);
        MEM32(engine_info.fullscreen) = 0;
    }
    if (options.seconds && !(options.measure ? measure_start() : test_run_start()))
        return 1;
    if (!options.original)
        discord_start(options.seconds != 0);
    if (!machine_run())
        return fail("Cannot start the thread of the game");
    return 0;
}
