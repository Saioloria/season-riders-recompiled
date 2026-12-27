#include "hud.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <psapi.h>

#include "api.h"
#include "controls.h"
#include "bar.h"
#include "engine_info.h"
#include "focus.h"
#include "graphics.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "pad_state.h"
#include "prompts.h"
#include "settings.h"
#include "view.h"

#define TIMES 1024
#define INTERRUPTION 400.0f
#define SLOW 25.0f
#define HALF_SECOND 500u
#define EDGE 0.012f
#define LINE 0.03f
#define SMALL_LINE 0.024f
#define LEAST_LINE 15.0f
#define LONGEST 480
#define MEGABYTE 1048576.0

static float times[TIMES];
static int written;
static unsigned picture_width, picture_height;
static int edges;

void hud_frame(void)
{
    static LARGE_INTEGER frequency, last;
    LARGE_INTEGER now;
    if (!frequency.QuadPart)
        QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&now);
    float took = last.QuadPart ? (float)((double)(now.QuadPart - last.QuadPart) * 1000.0 / (double)frequency.QuadPart) : INTERRUPTION;
    if (options.speed && took > SLOW && last.QuadPart)
        log_line("slow frame: %.0f ms", took);
    if (took < INTERRUPTION)
        times[written++ % TIMES] = took;
    last = now;
}

void hud_picture(unsigned width, unsigned height, int samples)
{
    picture_width = width;
    picture_height = height;
    edges = samples;
}

void hud_next(void)
{
    settings.hud = (settings.hud + 1) % SETTING_HUDS;
    controls_save();
}

static int slower(const void *a, const void *b)
{
    float first = *(const float *)a, second = *(const float *)b;
    return first < second ? 1 : first > second ? -1 : 0;
}

static float average(float *frame)
{
    float sum = 0.0f;
    int count = 0;
    for (int i = 0; i < min(written, TIMES) && sum < HALF_SECOND; i++) {
        sum += times[(written - 1 - i) % TIMES];
        count++;
    }
    *frame = count ? sum / (float)count : 0.0f;
    return *frame > 0.0f ? 1000.0f / *frame : 0.0f;
}

static float slowest_hundredth(void)
{
    static float sorted[TIMES];
    int count = min(written, TIMES), part = max(count / 100, 1);
    float sum = 0.0f;
    memcpy(sorted, times, sizeof(float) * (size_t)count);
    qsort(sorted, (size_t)count, sizeof *sorted, slower);
    for (int i = 0; i < min(part, count); i++)
        sum += sorted[i];
    return sum > 0.0f ? 1000.0f * (float)part / sum : 0.0f;
}

static double processor_share(void)
{
    static ULONGLONG used_before, before;
    FILETIME created, ended, kernel, user, clock;
    SYSTEM_INFO system;
    GetSystemInfo(&system);
    GetSystemTimeAsFileTime(&clock);
    if (!GetProcessTimes(GetCurrentProcess(), &created, &ended, &kernel, &user))
        return 0.0;
    ULONGLONG used = ((ULONGLONG)kernel.dwHighDateTime << 32 | kernel.dwLowDateTime) + ((ULONGLONG)user.dwHighDateTime << 32 | user.dwLowDateTime);
    ULONGLONG now = (ULONGLONG)clock.dwHighDateTime << 32 | clock.dwLowDateTime;
    double share = before && now > before ? (double)(used - used_before) * 100.0 / (double)(now - before) / system.dwNumberOfProcessors : 0.0;
    used_before = used;
    before = now;
    return share;
}

static double memory_used(void)
{
    PROCESS_MEMORY_COUNTERS counters = {.cb = sizeof counters};
    return GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof counters) ? (double)counters.PagefileUsage / MEGABYTE : 0.0;
}

static double processor_time(void)
{
    FILETIME created, ended, kernel, user;
    if (!GetProcessTimes(GetCurrentProcess(), &created, &ended, &kernel, &user))
        return 0.0;
    return (double)(((ULONGLONG)kernel.dwHighDateTime << 32 | kernel.dwLowDateTime) + ((ULONGLONG)user.dwHighDateTime << 32 | user.dwLowDateTime)) / 10000.0;
}

void hud_report_speed(void)
{
    static double before;
    float all = 0.0f;
    int count = min(written, TIMES);
    double used = processor_time();
    if (!count)
        return;
    for (int i = 0; i < count; i++)
        all += times[i];
    log_line("speed: %s, %.1f FPS, slowest hundredth %.1f, processor %.2f ms a frame, memory %.0f MB", api_name(), 1000.0f * (float)count / all, slowest_hundredth(),
             (used - before) / TIMES, memory_used());
    before = used;
}

static void describe(char *text, size_t size, float width, float height)
{
    float frame, rate = average(&frame);
    int at = snprintf(text, size, "%.0f FPS", rate);
    if (settings.hud != HUD_DETAILS)
        return;
    at += snprintf(text + at, size - (size_t)at, "   %.1f ms   1 %%: %.0f\n%s\n%s\n%u x %u", frame, slowest_hundredth(), api_name(), graphics_name(), picture_width,
                   picture_height);
    if (picture_width != (unsigned)width || picture_height != (unsigned)height)
        at += snprintf(text + at, size - (size_t)at, "   (%.0f x %.0f)", width, height);
    if (edges)
        at += snprintf(text + at, size - (size_t)at, "   %dx", edges);
    at += snprintf(text + at, size - (size_t)at, "\nCPU %.0f %%   %.0f MB", processor_share(), memory_used());
    if (pad_state.place_seen && GetTickCount() - pad_state.place_seen < HALF_SECOND * 2)
        at += snprintf(text + at, size - (size_t)at, "\nX %.1f   Y %.1f   Z %.1f", pad_state.place[0], pad_state.place[1], pad_state.place[2]);
    if (settings.pack[0])
        at += snprintf(text + at, size - (size_t)at, "\n%s", settings.pack);
    snprintf(text + at, size - (size_t)at, "\n%s   " SR_VERSION, engine_info.engine);
}

static uint32_t find_level(uint32_t object)
{
    for (uint32_t i = 0; i < view_child_count(object); i++) {
        uint32_t child = view_child(object, i);
        bool view = child && view_is_view(child);
        if (!child || !view_active(child) || (view && !view_visible(child)))
            continue;
        if (view && !strcmp(view_name(child), "PlayerLevel"))
            return child;
        uint32_t found = find_level(child);
        if (found)
            return found;
    }
    return 0;
}

static float below_level(float edge)
{
    uint32_t root = engine_info.engine_object ? MEM32(engine_info.engine_object) : 0, level = root && !focus_fills_screen() ? find_level(root) : 0;
    if (!level)
        return bar_level_bottom() + edge;
    rect_t place = view_rect(level);
    return place.y < place.height * 2.0f ? place.y + place.height + edge : edge;
}

void hud_show(float width, float height)
{
    static char text[LONGEST];
    static DWORD last;
    static int mode;
    static float top;
    DWORD now = GetTickCount();
    if (settings.hud == HUD_OFF || options.original)
        return;
    if (now - last >= HALF_SECOND || mode != settings.hud) {
        describe(text, sizeof text, width, height);
        top = below_level(height * EDGE);
        last = now;
        mode = settings.hud;
    }
    float line = max(height * (settings.hud == HUD_DETAILS ? SMALL_LINE : LINE), LEAST_LINE);
    prompts_add_lines(text, height * EDGE, top, line);
}
