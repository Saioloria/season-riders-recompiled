#include "quality.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "controls.h"
#include "display.h"
#include "effects.h"
#include "graphics.h"
#include "log.h"
#include "options.h"
#include "pace.h"
#include "pointer.h"
#include "settings.h"

#define STRONG_CARD 1800
#define STRONGEST_CARD 3000
#define FAIR_CARD 480
#define FAIR_CORES 4
#define STRONG_CORES 6
#define FAIR_MEMORY 6000
#define MUCH_MEMORY 12000
#define MOST_SAMPLES 100000000.0
#define MOST_ROWS 4320
#define LEAST_ROWS 480
#define OLD_ROWS 768.0f
#define ROWS_LOW 900
#define ROWS_MEDIUM 1440
#define ENLARGED 1.5f
#define WINDOW 8.0
#define INTERRUPTION 0.25
#define SLOW 0.7
#define BETTER 1.08
#define USUAL_RATE 60.0

static int slow_by;
static bool chosen;
static edition_t edition;

static quality_t found_level(void)
{
    static int found = -1;
    if (found >= 0)
        return (quality_t)found;
    unsigned card = graphics_memory(), cores = (unsigned)SDL_GetNumLogicalCPUCores(), megabytes = (unsigned)SDL_GetSystemRAM();
    if (card >= STRONGEST_CARD && cores >= STRONG_CORES)
        found = LEVEL_HIGHEST;
    else if ((card >= STRONG_CARD && cores >= FAIR_CORES) || (!card && cores >= STRONG_CORES && megabytes >= MUCH_MEMORY))
        found = LEVEL_HIGH;
    else if (card >= FAIR_CARD || (cores >= FAIR_CORES && megabytes >= FAIR_MEMORY))
        found = LEVEL_MEDIUM;
    else
        found = LEVEL_LOW;
    if (settings.found != found + 1)
        settings.lowered = 0;
    settings.found = found + 1;
    settings_follow_effects();
    log_line("computer: %u cores, %u MB, level %d of %d, lowered by %d", cores, megabytes, found, LEVEL_HIGHEST, settings.lowered);
    return (quality_t)found;
}

static const picture_step_t *measured_step(void)
{
    if (settings.quality || settings.measured < 1 || settings.measured > SETTING_STEPS_OF_PICTURE || settings.measured_rows < LEAST_ROWS)
        return NULL;
    return &settings_picture_steps[max(settings.measured - 1 - settings.lowered, 0)];
}

static quality_t measured_level(void)
{
    static const quality_t of_step[SETTING_STEPS_OF_PICTURE] = {LEVEL_LOW, LEVEL_LOW, LEVEL_MEDIUM, LEVEL_HIGH, LEVEL_HIGH, LEVEL_HIGHEST, LEVEL_HIGHEST, LEVEL_HIGHEST, LEVEL_HIGHEST};
    return of_step[measured_step() - settings_picture_steps];
}

quality_t quality_level(void)
{
    if (settings.quality)
        return (quality_t)(settings.quality - 1);
    if (measured_step())
        return measured_level();
    return (quality_t)max((int)found_level() - settings.lowered, LEVEL_LOW);
}

edition_t quality_edition(void)
{
    return chosen ? edition : settings_edition();
}

bool quality_is_old(void)
{
    return !options.original && quality_edition() == EDITION_ORIGINAL;
}

bool quality_hides_packs(void)
{
    return quality_is_old();
}

static int forced[SCENE_LOOKS];
static bool is_forced;

const int *quality_looks(void)
{
    static int levels[SCENE_LOOKS];
    const int *wanted = settings.looks_off && !(chosen && edition == EDITION_REMASTERED_PLUS) ? NULL : chosen ? settings_looks_of_plus() : settings.scene;
    if (is_forced)
        return forced;
    for (int i = 0; i < SCENE_LOOKS; i++)
        levels[i] = wanted && settings_look_is_built((scene_look_t)i) ? wanted[i] : 0;
    return levels;
}

void quality_test_looks(const int *levels)
{
    is_forced = levels != NULL;
    if (levels)
        memcpy(forced, levels, sizeof forced);
}

static float old_scale(int height)
{
    return (float)height > OLD_ROWS ? OLD_ROWS / (float)height : 1.0f;
}

void quality_next_edition(void)
{
    static const char *const names[EDITIONS] = {"original", "remastered", "remastered+"};
    edition = (edition_t)((quality_edition() + 1) % EDITIONS);
    if (edition == EDITION_REMASTERED_PLUS && !effects_possible())
        edition = EDITION_ORIGINAL;
    chosen = true;
    log_line("picture: %s, textures %s", names[edition], edition != EDITION_ORIGINAL && settings.pack[0] ? settings.pack : "original");
    display_picture_changed();
}

void quality_follow_settings(void)
{
    chosen = false;
}

int quality_sharpness(void)
{
    static const int of_level[QUALITIES] = {1, 4, 16, 16}, of_setting[SETTING_SHARPNESSES] = {0, 1, 4, 16};
    return quality_is_old() ? 1 : settings.sharpness ? of_setting[settings.sharpness] : of_level[quality_level()];
}

float quality_scale(int width, int height)
{
    static const float of_setting[SETTING_RESOLUTIONS] = {0.0f, 0.5f, 0.75f, 1.0f, 1.25f, 1.5f, 2.0f};
    float scale = of_setting[settings.resolution];
    if (options.original || width <= 0 || height <= 0)
        return 1.0f;
    if (quality_is_old())
        return old_scale(height);
    const picture_step_t *step = settings.resolution ? NULL : measured_step();
    if (options.seconds && !step && !settings.resolution && !settings.quality)
        return 1.0f;
    if (step) {
        scale = of_setting[step->resolution] * (float)settings.measured_rows / (float)height;
        if (height > ROWS_TO_ENLARGE)
            scale = min(scale, 1.0f);
        scale = min(scale, of_setting[SETTING_RESOLUTIONS - 1]);
    } else if (!settings.resolution) {
        quality_t level = quality_level();
        int most = level == LEVEL_LOW ? ROWS_LOW : level == LEVEL_MEDIUM ? ROWS_MEDIUM : MOST_ROWS;
        scale = level == LEVEL_HIGHEST && height <= ROWS_TO_ENLARGE ? ENLARGED : min(1.0f, (float)most / (float)height);
    }
    scale = min(scale, (float)MOST_ROWS / (float)height);
    return scale < 1.0f ? max(scale, min(1.0f, (float)LEAST_ROWS / (float)height)) : scale;
}

int quality_edges(int width, int height)
{
    return quality_is_old() ? 0 : quality_smooth_edges(width, height);
}

int quality_smooth_edges(int width, int height)
{
    const picture_step_t *measured = measured_step();
    int step = settings.edges != EDGES_AUTOMATIC ? settings.edges : measured ? measured->edges : (int)quality_level();
    while (step > 0 && (double)width * height * (1 << step) > MOST_SAMPLES)
        step--;
    return step;
}

bool quality_wants_packs(void)
{
    return graphics_has_room() && (settings.quality || quality_level() > LEVEL_LOW);
}

bool quality_wants_looks(void)
{
    if (is_forced)
        return true;
    if (chosen)
        return edition == EDITION_REMASTERED_PLUS;
    return true;
}

static double wanted_rate(void)
{
    double rate = atoi(settings_rates[settings.rate]);
    return rate > 0.0 && rate < USUAL_RATE ? rate : USUAL_RATE;
}

static void judge(double rate)
{
    static double before;
    static int slow;
    static bool given_up;
    if (before > 0.0) {
        bool helped = rate > before * BETTER;
        log_line("quality: %.0f frames a second, before %.0f", rate, before);
        before = 0.0;
        slow = 0;
        if (!helped) {
            settings.lowered--;
            given_up = true;
            display_picture_changed();
        }
        controls_save();
        return;
    }
    slow = rate < wanted_rate() * SLOW ? slow + 1 : 0;
    if (slow >= 2 && quality_edition() == EDITION_REMASTERED_PLUS && settings_lower_effects()) {
        slow = 0;
        log_line("effects: only %.0f frames a second, lowered by %d", rate, settings.effects_lowered);
        controls_save();
        return;
    }
    if (slow < 2 || given_up || settings.quality || quality_level() == LEVEL_LOW || (measured_step() && settings.lowered >= settings.measured - 1))
        return;
    before = rate;
    settings.lowered++;
    log_line("quality: only %.0f frames a second, level %d from here", rate, quality_level());
    display_picture_changed();
}

void quality_watch(void)
{
    static LARGE_INTEGER frequency, last;
    static double time;
    static int count;
    LARGE_INTEGER now;
    if (slow_by)
        Sleep((DWORD)slow_by * (1 + quality_level()));
    if (options.original || (options.seconds && !slow_by))
        return;
    if (!frequency.QuadPart)
        QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&now);
    double used = (double)(now.QuadPart - last.QuadPart) / (double)frequency.QuadPart;
    last = now;
    if (used > INTERRUPTION || !pointer_focused() || pace_calm()) {
        time = 0.0;
        count = 0;
        return;
    }
    time += used;
    count++;
    if (time < WINDOW)
        return;
    judge(count / time);
    time = 0.0;
    count = 0;
}

void quality_test_slow(int milliseconds)
{
    slow_by = milliseconds;
}
