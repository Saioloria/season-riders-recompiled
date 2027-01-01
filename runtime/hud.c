#include "hud.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "computer.h"
#include "api.h"
#include "controls.h"
#include "bar.h"
#include "caption.h"
#include "display.h"
#include "engine_info.h"
#include "film.h"
#include "focus.h"
#include "graphics.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "pace.h"
#include "packs.h"
#include "pad_state.h"
#include "prompts.h"
#include "quality.h"
#include "settings.h"
#include "view.h"
#include "words.h"

#define TIMES 1024
#define INTERRUPTION 400.0f
#define SLOW 25.0f
#define STUTTER 2.0f
#define STUTTER_LEAST 20.0f
#define COLUMNS 100
#define COLUMN_TIME 50
#define CURVE_TIMES 4.0f
#define FAIR_TIMES 1.5f
#define BAD_TIMES 2.2f
#define GOOD 0.9f
#define FAIR 0.5f
#define FAIR_RATE 40.0f
#define OUTSIDE 500u
#define MOST_LINES 300
#define LONG_WAIT 12.0f
#define BAR 0xB0FFFFFF
#define BAR_FAIR 0xFFF5CE55
#define BAR_BAD 0xFFFF4040
#define BAR_LOADING 0x60FFFFFF
#define HALF_SECOND 500u
#define EDGE 0.012f
#define LINE 0.03f
#define SMALL_LINE 0.024f
#define LEAST_LINE 15.0f
#define LONGEST 480
#define MEGABYTE 1048576.0
#define SAVED_GAME ".sav"

static float times[TIMES];
static int written;
static unsigned picture_width, picture_height;
static int edges;
static const char *reason;
static float column_times[COLUMNS];
static Uint32 column_colors[COLUMNS];
static Uint64 column;
static int stutters;
static SDL_AtomicInt brake;
static float waited;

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

void hud_test_stutter(int milliseconds)
{
    SDL_SetAtomicInt(&brake, milliseconds);
}

void hud_reason(const char *why)
{
    if (!reason)
        reason = why;
}

void hud_file(const char *path, bool writes)
{
    const char *ending = strrchr(path, '.');
    if (ending && !SDL_strcasecmp(ending, SAVED_GAME))
        hud_reason(writes ? "the game is saved" : "a saved game is loaded");
    else
        hud_reason(writes ? "a file is written" : "a file is read");
}

void hud_waited(uint64_t since, const char *why)
{
    float spent = (float)(SDL_GetTicksNS() - since) / 1e6f;
    waited += spent;
    if (spent > LONG_WAIT)
        hud_reason(why);
}

static const char *place(void)
{
    if (film_ticks() - pad_state.world_seen > OUTSIDE)
        return "outside the world";
    return focus_active() ? "in the world, in a window or dialogue" : pad_state.ridden_seen && film_ticks() - pad_state.ridden_seen < OUTSIDE ? "on the horse" : "on foot";
}

static const char *why(float took)
{
    if (reason)
        return reason;
    if (took >= INTERRUPTION)
        return "the computer slept or the game was held";
    return waited * 2.0f > took ? "it waited at several places" : "the game itself took that long";
}

static Uint32 judge(float took)
{
    float frame, rate = average(&frame), goal = 1000.0f / pace_goal();
    bool in_world = film_ticks() - pad_state.world_seen <= OUTSIDE;
    if (rate > 0.0f && took > max(max(frame, goal) * STUTTER, STUTTER_LEAST)) {
        if (stutters++ < MOST_LINES)
            log_line("stutter: %.0f ms instead of %.0f, %.0f of them waiting, %s, %s", took, frame, waited, place(), why(took));
        return in_world ? BAR_BAD : BAR_LOADING;
    }
    if (took > goal * BAD_TIMES && took > STUTTER_LEAST)
        return in_world ? BAR_BAD : BAR_LOADING;
    return took > goal * FAIR_TIMES ? BAR_FAIR : BAR;
}

static void draw_into_curve(float took)
{
    Uint64 now = SDL_GetTicks() / COLUMN_TIME;
    Uint32 color = judge(took);
    int passed = column ? (int)min(now - column, (Uint64)COLUMNS) : 0;
    for (int i = 0; i < passed; i++) {
        int at = (int)((now - (Uint64)i) % COLUMNS);
        column_times[at] = took;
        column_colors[at] = color;
    }
    if (!passed && took > column_times[now % COLUMNS]) {
        column_times[now % COLUMNS] = took;
        column_colors[now % COLUMNS] = color;
    }
    column = now;
    reason = NULL;
    waited = 0.0f;
}

void hud_frame(void)
{
    static LARGE_INTEGER frequency, last;
    LARGE_INTEGER now;
    int held = SDL_SetAtomicInt(&brake, 0);
    if (held) {
        hud_reason("the brake of the test");
        SDL_Delay((Uint32)held);
    }
    if (!frequency.QuadPart)
        QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&now);
    float took = last.QuadPart ? (float)((double)(now.QuadPart - last.QuadPart) * 1000.0 / (double)frequency.QuadPart) : INTERRUPTION;
    if (options.speed && took > SLOW && last.QuadPart)
        log_line("slow frame: %.0f ms", took);
    if (last.QuadPart)
        draw_into_curve(took);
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
    static double used_before;
    static Uint64 before;
    double used = computer_time_used();
    Uint64 now = SDL_GetTicksNS();
    double share = before && now > before ? (used - used_before) * 100.0 / ((double)(now - before) / 1000000.0) / SDL_GetNumLogicalCPUCores() : 0.0;
    used_before = used;
    before = now;
    return share;
}

void hud_report_speed(void)
{
    static double before;
    float all = 0.0f;
    int count = min(written, TIMES);
    double used = computer_time_used();
    if (!count)
        return;
    for (int i = 0; i < count; i++)
        all += times[i];
    log_line("speed: %s, %.1f FPS, slowest hundredth %.1f, processor %.2f ms a frame, memory %.0f MB", api_name(), 1000.0f * (float)count / all, slowest_hundredth(),
             (used - before) / TIMES, computer_memory_used());
    before = used;
}

static const char *ink_of(float rate)
{
    float goal = pace_goal();
    return rate >= goal * GOOD ? CAPTION_GOOD : rate >= min(goal * FAIR, FAIR_RATE) ? CAPTION_FAIR : CAPTION_BAD;
}

static void show_curve(void)
{
    float heights[COLUMNS], most = 1000.0f / pace_goal() * CURVE_TIMES;
    Uint32 colors[COLUMNS];
    for (int i = 0; i < COLUMNS; i++) {
        int at = (int)((column + 1 + (Uint64)i) % COLUMNS);
        heights[i] = min(column_times[at] / most, 1.0f);
        colors[i] = column_colors[at];
    }
    prompts_add_curve(heights, colors, COLUMNS, 1.0f / CURVE_TIMES);
}

static void describe(char *text, size_t size, float width, float height)
{
    float frame, rate = average(&frame), slowest = slowest_hundredth();
    int at = snprintf(text, size, "%s%.0f FPS" CAPTION_PLAIN "   1 %%: %s%.0f" CAPTION_PLAIN, ink_of(rate), rate, ink_of(slowest), slowest);
    if (settings.hud != HUD_DETAILS)
        return;
    char factor[16];
    float scale = display_scale() * (float)picture_height / height;
    at += snprintf(text + at, size - (size_t)at, "   %.1f ms\n%s\n%s\n%.0f x %.0f", frame, api_name(), graphics_name(), width / display_scale(), height / display_scale());
    if (SDL_fabsf(scale - 1.0f) > 0.005f)
        at += snprintf(text + at, size - (size_t)at, "   (%s)", settings_times(factor, sizeof factor, scale, words_language() != 0));
    if (edges)
        at += snprintf(text + at, size - (size_t)at, "   MSAA %dx", edges);
    at += snprintf(text + at, size - (size_t)at, "\nCPU %.0f %%   %.0f MB", processor_share(), computer_memory_used());
    if (pad_state.place_seen && film_ticks() - pad_state.place_seen < HALF_SECOND * 2)
        at += snprintf(text + at, size - (size_t)at, "\nX %.1f   Y %.1f   Z %.1f", pad_state.place[0], pad_state.place[1], pad_state.place[2]);
    if (settings.pack[0] && !quality_hides_packs())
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
    uint32_t root = engine_info.engine_object ? MEM32(engine_info.engine_object) : 0, level = root ? find_level(root) : 0;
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
    DWORD now = film_ticks();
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
    show_curve();
}
