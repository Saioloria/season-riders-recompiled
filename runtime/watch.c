#include "watch.h"

#include <stdint.h>
#include <windows.h>

#include "direct3d.h"
#include "log.h"

static const char *shot_path;

static BOOL CALLBACK report_window(HWND window, LPARAM count)
{
    DWORD process;
    char title[128] = "";
    RECT area;
    GetWindowThreadProcessId(window, &process);
    if (process != GetCurrentProcessId() || !IsWindowVisible(window))
        return TRUE;
    wchar_t wide[64] = L"";
    InternalGetWindowText(window, wide, 64);
    WideCharToMultiByte(CP_UTF8, 0, wide, -1, title, sizeof title, NULL, NULL);
    GetClientRect(window, &area);
    log_line("window \"%s\" %ldx%ld", title, area.right, area.bottom);
    ++*(int *)count;
    return TRUE;
}

static DWORD WINAPI watch(LPVOID seconds)
{
    int windows = 0;
    Sleep((DWORD)(uintptr_t)seconds * 1000);
    EnumWindows(report_window, (LPARAM)&windows);
    if (shot_path[0])
        direct3d_request_picture(shot_path);
    log_line("test run over, %d windows, %u frames", windows, direct3d_frames());
    TerminateProcess(GetCurrentProcess(), windows ? 0 : 4);
    return 0;
}

void watch_start(unsigned seconds, const char *shot)
{
    shot_path = shot;
    CloseHandle(CreateThread(NULL, 0, watch, (LPVOID)(uintptr_t)seconds, 0, NULL));
}
