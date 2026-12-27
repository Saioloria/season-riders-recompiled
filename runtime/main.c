#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "api.h"
#include "code.h"
#include "controls.h"
#include "crash.h"
#include "crash_report.h"
#include "discord.h"
#include "engine_info.h"
#include "hash.h"
#include "imports.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "test_run.h"

#define GUEST_STACK (64u << 20)
#define CRASH_STACK (128u << 10)

static int (*find_exception_frame)(uint32_t address);

recomp_func_t recomp_lookup_manual(uint32_t address)
{
    (void)address;
    return NULL;
}

static int stop_at_unknown_address(uint32_t address)
{
    if (find_exception_frame && find_exception_frame(address))
        return 1;
    if (address == RECOMP_RETADDR)
        return 0;
    char what[96];
    snprintf(what, sizeof what, "There is no function at 0x%08X, called from sub_%08X.", address, g_cur_func);
    crash_report(what, NULL);
    recomp_report_state("call of an unknown address");
    log_fatal("no function at 0x%08X, called from sub_%08X. If it is one, add it to extra_entries of engine %s",
              address, g_cur_func, engine_info.engine);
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

static DWORD WINAPI run_game(LPVOID unused)
{
    (void)unused;
    native32_call_guest(engine_info.entry_point, 0, NULL);
    log_line("the entry point returned");
    return 0;
}

int main(int argc, char **argv)
{
    if (api_is_probe(argc, argv))
        return api_probe();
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
    if (options.seconds) {
        int code = native32_headless();
        if (code != -1)
            return code;
        if (!GetEnvironmentVariableA("NATIVE32_HEADLESS", NULL, 0)) {
            log_line("no hidden desktop for the test run, not starting it on the visible one");
            return 1;
        }
    }
    if (!options.original)
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    SetEnvironmentVariableA("PCRECOMP_MUTE", options.seconds ? "1" : "0");
    if (GetFileAttributesA(options.exe) == INVALID_FILE_ATTRIBUTES)
        return fail("%s is missing. Unpack the game first", options.exe);
    if (!native32_hold_image(options.exe, engine_info.image_base))
        return fail("Cannot reserve the memory of the game for %s", options.exe);
    if (options.log[0] && !log_open(options.log))
        return 1;
    int sdl = SDL_GetVersion();
    log_line("Season Riders Recompiled " SR_VERSION ", %s, %s form, SDL %d.%d.%d", engine_info.engine,
             engine_info.form, SDL_VERSIONNUM_MAJOR(sdl), SDL_VERSIONNUM_MINOR(sdl), SDL_VERSIONNUM_MICRO(sdl));
    if (!is_expected_executable())
        return fail("%s is not the executable this program was made from (%s, %s form)", options.exe,
                    engine_info.engine, engine_info.form);
    if (options.user[0] && !CreateDirectoryA(options.user, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
        return fail("Cannot create %s", options.user);
    controls_load();
    if (!SetCurrentDirectoryA(options.game))
        return fail("Cannot open %s", options.game);
    native32_init();
    native32_find_loaded = code_find;
    native32_guest_seh = 1;
    find_exception_frame = recomp_eh_jump_hook;
    recomp_eh_jump_hook = stop_at_unknown_address;
    ULONG spare = CRASH_STACK;
    SetThreadStackGuarantee(&spare);
    SetUnhandledExceptionFilter(crash_filter);
    imports_install();
    if (!native32_map(options.exe, engine_info.image_base))
        return fail("Cannot load %s", options.exe);
    if (native32_bind(engine_info.image_base, NULL, 0))
        return fail("A library of the game is missing. d3dx9_28.dll comes with DirectX\\DXSETUP.exe on the disc");
    if (options.windowed || !options.original) {
        if (!engine_info.fullscreen)
            return fail("--windowed is not known for engine %s", engine_info.engine);
        MEM32(engine_info.fullscreen) = 0;
    }
    if (options.seconds && !test_run_start())
        return 1;
    if (!options.original)
        discord_start(options.seconds != 0);
    HANDLE thread = CreateThread(NULL, GUEST_STACK, run_game, NULL, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
    if (!thread)
        return fail("Cannot start the thread of the game");
    test_run_watch(thread);
    WaitForSingleObject(thread, INFINITE);
    return 0;
}
