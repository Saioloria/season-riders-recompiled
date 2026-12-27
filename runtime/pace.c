#include "pace.h"

#include <SDL3/SDL.h>
#include <d3d9.h>
#include <stdlib.h>
#include <windows.h>
#ifdef _WIN32
#include <timeapi.h>
#endif

#include "options.h"
#include "settings.h"

#define EARLY 2
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 2
#endif

static bool follows_monitor(void)
{
    return options.original || settings.rate == RATE_MONITOR;
}

UINT pace_interval(void)
{
    return !options.speed && (follows_monitor() || settings.vsync) ? D3DPRESENT_INTERVAL_DEFAULT : D3DPRESENT_INTERVAL_IMMEDIATE;
}

#ifdef _WIN32
static void sleep_for(LONGLONG ticks, LONGLONG frequency)
{
    static HANDLE timer;
    if (!timer)
        timer = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!timer) {
        timer = CreateWaitableTimerW(NULL, FALSE, NULL);
        timeBeginPeriod(1);
    }
    LARGE_INTEGER due = {.QuadPart = -(ticks * 10000000 / frequency)};
    if (timer && SetWaitableTimer(timer, &due, 0, NULL, NULL, FALSE))
        WaitForSingleObject(timer, INFINITE);
}
#else
static void sleep_for(LONGLONG ticks, LONGLONG frequency)
{
    SDL_DelayNS((Uint64)(ticks * 1000000000 / frequency));
}
#endif

void pace_wait(void)
{
    static LARGE_INTEGER frequency;
    static LONGLONG next;
    LARGE_INTEGER now;
    if (options.speed || follows_monitor() || settings.rate == RATE_UNLIMITED)
        return;
    if (!frequency.QuadPart)
        QueryPerformanceFrequency(&frequency);
    LONGLONG frame = frequency.QuadPart / max(atoi(settings_rates[settings.rate]), 1), early = frequency.QuadPart * EARLY / 1000;
    QueryPerformanceCounter(&now);
    if (next - now.QuadPart > early)
        sleep_for(next - now.QuadPart - early, frequency.QuadPart);
    while (now.QuadPart < next) {
        SDL_CPUPauseInstruction();
        QueryPerformanceCounter(&now);
    }
    next = max(next + frame, now.QuadPart);
}
