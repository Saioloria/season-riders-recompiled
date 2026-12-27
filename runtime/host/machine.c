#include "machine.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

#include "code.h"
#include "crash.h"
#include "engine_info.h"
#include "files.h"
#include "hidden.h"
#include "imports.h"
#include "log.h"
#include "native32.h"
#include "objects.h"
#include "options.h"
#include "paths.h"
#include "pe_loader.h"
#include "shim.h"

#define FIRST_GUEST 0x400000u

static int (*find_exception_frame)(uint32_t address);
static pe_image game;

void recomp_report_state(const char *why)
{
    log_line("%s, in sub_%08X, called %s last", why, g_cur_func, g_cur_import ? g_cur_import : "nothing");
    log_line("eax %08X ebx %08X ecx %08X edx %08X esi %08X edi %08X ebp %08X esp %08X", g_eax, g_ebx, g_ecx, g_edx, g_esi, g_edi, g_ebp, g_esp);
}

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
    log_fatal("no function at 0x%08X, called from sub_%08X. If it is one, add it to extra_entries of engine %s", address, g_cur_func, engine_info.engine);
}

#ifdef _WIN32
static bool enter_folder(const char *folder)
{
    return SetCurrentDirectoryA(folder);
}

#else
static bool enter_folder(const char *folder)
{
    return !chdir(folder);
}
#endif

bool machine_hide(int *code)
{
    return hidden_start(code);
}

bool machine_reserve(void)
{
    hle_mem_init();
    return true;
}

static int is_import(uint32_t address)
{
    return address - game.base >= game.span;
}

const char *machine_load(void)
{
    static char problem[MAX_PATH + 40];
    if (!enter_folder(options.game) || !paths_start()) {
        snprintf(problem, sizeof problem, "Cannot open %s", options.game);
        return problem;
    }
    hle_find_loaded = code_find;
    find_exception_frame = recomp_eh_jump_hook;
    recomp_eh_jump_hook = stop_at_unknown_address;
    crash_watch();
    imports_install();
    objects_register();
    window_register();
    win32hle_register(win32hle_kernel32);
    win32hle_register(win32hle_kernel32_ext);
    win32hle_register(win32hle_kernel32_crt);
    win32hle_register(win32hle_module);
    hle_set_command_line(engine_info.exe_name);
    if (recomp_pe_map(options.exe, &game)) {
        snprintf(problem, sizeof problem, "Cannot load %s", options.exe);
        return problem;
    }
    char guest[MAX_PATH];
    snprintf(guest, sizeof guest, PATHS_GAME "%s", engine_info.exe_name);
    hle_module_add(guest, game.base, game.resource_rva, game.resource_size, 1);
    recomp_pe_bind(&game, hle_resolve_or_stub);
    recomp_is_import = is_import;
    return NULL;
}

bool machine_run(void)
{
    mach_enter();
    native32_call_guest(engine_info.entry_point, 0, NULL);
    mach_leave();
    log_line("the entry point returned");
    return true;
}

uint32_t machine_stamp(void)
{
    char path[MAX_PATH];
    return hle_exe_path(path, sizeof path) ? files_stamp(path) : 0;
}
