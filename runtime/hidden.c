#include "hidden.h"

#include <SDL3/SDL.h>

#include "log.h"
#include "options.h"

#define HIDDEN "SEASON_RIDERS_HIDDEN"

#ifdef _WIN32
#include <windows.h>

bool hidden_start(int *code)
{
    char name[64];
    STARTUPINFOA start = {.cb = sizeof start, .lpDesktop = name};
    PROCESS_INFORMATION child;
    DWORD result = 1;
    if (GetEnvironmentVariableA(HIDDEN, NULL, 0))
        return true;
    *code = 1;
    SDL_snprintf(name, sizeof name, "season-riders-%lu", GetCurrentProcessId());
    HDESK desktop = CreateDesktopA(name, NULL, NULL, 0, GENERIC_ALL, NULL);
    SetEnvironmentVariableA(HIDDEN, name);
    if (!desktop || !CreateProcessA(NULL, GetCommandLineA(), NULL, NULL, TRUE, 0, NULL, NULL, &start, &child)) {
        log_line("no hidden desktop for the test run, not starting it on the visible one");
        return false;
    }
    WaitForSingleObject(child.hProcess, INFINITE);
    GetExitCodeProcess(child.hProcess, &result);
    CloseHandle(child.hThread);
    CloseHandle(child.hProcess);
    CloseDesktop(desktop);
    *code = (int)result;
    return false;
}
#elif defined(__APPLE__)
bool hidden_start(int *code)
{
    (void)code;
    SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    return true;
}
#else
bool hidden_start(int *code)
{
    if (SDL_getenv(HIDDEN))
        return true;
    log_line("a test run wants a display of its own. Start it there with " HIDDEN "=1");
    *code = 1;
    return false;
}
#endif

bool hidden_window(void)
{
#ifdef __APPLE__
    return options.seconds != 0;
#else
    return false;
#endif
}
