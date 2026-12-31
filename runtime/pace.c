#include "pace.h"

#include <SDL3/SDL.h>
#include <d3d9.h>
#include <stdlib.h>
#include <windows.h>
#ifdef _WIN32
#include <timeapi.h>
#endif

#include "display.h"
#include "film.h"
#include "log.h"
#include "options.h"
#include "pad_state.h"
#include "pointer.h"
#include "settings.h"

#define EARLY 2
#define USUAL_RATE 60.0f
#define FASTER 1.2f
#define UNSEEN_RATE 10
#define BEHIND_RATE 30
#define PAUSE_RATE 60
#define PAUSE_RATE_PAD 30
#define MENU_AFTER 1000u
#define ASK_POWER 10000u
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 2
#endif

static float monitor_rate(void)
{
    const SDL_DisplayMode *mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
    return mode && mode->refresh_rate > 1.0f ? mode->refresh_rate : USUAL_RATE;
}

static int chosen_limit(void)
{
    if (options.original || settings.rate == RATE_UNLIMITED)
        return 0;
    if (settings.rate != RATE_MONITOR)
        return max(atoi(settings_rates[settings.rate]), 1);
    return settings.measured_rate && monitor_rate() > (float)settings.measured_rate * FASTER ? settings.measured_rate : 0;
}

static bool tested_battery;

void pace_test_battery(bool on_battery)
{
    tested_battery = on_battery;
}

static bool on_battery(void)
{
    static bool battery;
    static uint32_t asked;
    if (options.seconds)
        return tested_battery;
    if (!asked || film_ticks() - asked > ASK_POWER) {
        asked = film_ticks();
        battery = SDL_GetPowerInfo(NULL, NULL) == SDL_POWERSTATE_ON_BATTERY;
    }
    return battery;
}

static int calm_rate(void)
{
    if (options.original || options.speed || options.measure || film_runs() || film_counts())
        return 0;
    if (display_window() && IsIconic(display_window()))
        return UNSEEN_RATE;
    if (!pointer_focused())
        return BEHIND_RATE;
    if (!pad_state.world_seen || film_ticks() - pad_state.world_seen < MENU_AFTER || !on_battery())
        return 0;
    return pad_state.in_use ? PAUSE_RATE_PAD : PAUSE_RATE;
}

int pace_calm(void)
{
    static int before;
    int now = calm_rate();
    if (now != before && now)
        log_line("pace: %d pictures a second while nobody plays", now);
    else if (now != before)
        log_line("pace: as many pictures as before");
    before = now;
    return now;
}

static int limit(void)
{
    int chosen = chosen_limit(), calm = calm_rate();
    return calm && (!chosen || calm < chosen) ? calm : chosen;
}

UINT pace_interval(void)
{
    return !options.speed && (options.original || settings.rate == RATE_MONITOR || settings.vsync) ? D3DPRESENT_INTERVAL_DEFAULT : D3DPRESENT_INTERVAL_IMMEDIATE;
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

static float goal_of(int most)
{
    if (options.seconds && !options.speed && !options.real_pace)
        return options.frame_rate ? (float)options.frame_rate : USUAL_RATE;
    return most ? (float)most : monitor_rate();
}

float pace_goal(void)
{
    return goal_of(limit());
}

float pace_rate(void)
{
    return goal_of(chosen_limit());
}

void pace_wait(void)
{
    static LARGE_INTEGER frequency;
    static LONGLONG next;
    LARGE_INTEGER now;
    pace_calm();
    const int rate = options.speed ? 0 : limit();
    if (!rate)
        return;
    if (!frequency.QuadPart)
        QueryPerformanceFrequency(&frequency);
    LONGLONG frame = frequency.QuadPart / rate, early = frequency.QuadPart * EARLY / 1000;
    QueryPerformanceCounter(&now);
    if (next - now.QuadPart > early)
        sleep_for(next - now.QuadPart - early, frequency.QuadPart);
    while (now.QuadPart < next) {
        SDL_CPUPauseInstruction();
        QueryPerformanceCounter(&now);
    }
    next = max(next + frame, now.QuadPart);
}
