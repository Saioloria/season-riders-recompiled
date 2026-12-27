#include "machine.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <windows.h>

#include "code.h"
#include "crash.h"
#include "crash_report.h"
#include "engine_info.h"
#include "imports.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "test_run.h"

#define GUEST_STACK (64u << 20)

static int (*find_exception_frame)(uint32_t address);

static int stop_at_unknown_address(uint32_t address)
{
    if (find_exception_frame && find_exception_frame(address))
        return 1;
    if (address == RECOMP_RETADDR)
        return 0;
    char what[96];
    snprintf(what, sizeof what, "There is no function at 0x%08X, called from sub_%08X.", address, g_cur_func);
    crash_report(what);
    recomp_report_state("call of an unknown address");
    log_fatal("no function at 0x%08X, called from sub_%08X. If it is one, add it to extra_entries of engine %s",
              address, g_cur_func, engine_info.engine);
}

bool machine_hide(int *code)
{
    *code = native32_headless();
    if (*code != -1)
        return false;
    if (GetEnvironmentVariableA("NATIVE32_HEADLESS", NULL, 0))
        return true;
    log_line("no hidden desktop for the test run, not starting it on the visible one");
    *code = 1;
    return false;
}

bool machine_reserve(void)
{
    if (!options.original)
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    SetEnvironmentVariableA("PCRECOMP_MUTE", options.seconds ? "1" : "0");
    return native32_hold_image(options.exe, engine_info.image_base) != 0;
}

const char *machine_load(void)
{
    static char problem[MAX_PATH + 40];
    if (!SetCurrentDirectoryA(options.game)) {
        snprintf(problem, sizeof problem, "Cannot open %s", options.game);
        return problem;
    }
    native32_init();
    native32_find_loaded = code_find;
    native32_guest_seh = 1;
    find_exception_frame = recomp_eh_jump_hook;
    recomp_eh_jump_hook = stop_at_unknown_address;
    crash_watch();
    imports_install();
    if (!native32_map(options.exe, engine_info.image_base)) {
        snprintf(problem, sizeof problem, "Cannot load %s", options.exe);
        return problem;
    }
    if (native32_bind(engine_info.image_base, NULL, 0))
        return "A library of the game is missing. d3dx9_28.dll comes with DirectX\\DXSETUP.exe on the disc";
    return NULL;
}

static DWORD WINAPI run_game(LPVOID unused)
{
    (void)unused;
    native32_call_guest(engine_info.entry_point, 0, NULL);
    log_line("the entry point returned");
    return 0;
}

bool machine_run(void)
{
    HANDLE thread = CreateThread(NULL, GUEST_STACK, run_game, NULL, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL);
    if (!thread)
        return false;
    test_run_watch(thread);
    WaitForSingleObject(thread, INFINITE);
    return true;
}
