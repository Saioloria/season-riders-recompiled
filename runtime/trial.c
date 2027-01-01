#include "trial.h"

#include <SDL3/SDL.h>

#include "controls.h"
#include "effects.h"
#include "focus.h"
#include "log.h"
#include "notice.h"
#include "options.h"
#include "quality.h"
#include "render9.h"
#include "settings.h"
#include "settings_menu.h"
#include "start.h"

#define WARMS 900
#define SETTLES 350
#define MEASURES 350
#define WAITS 2500
#define SHARE 0.55f
#define LEAST_RATE 60.0f
#define MOST_RATE 100.0f

static bool asked;
static int step = -1;
static bool measures;
static Uint64 since;
static float times[STRENGTHS];

void trial_ask(void)
{
    asked = true;
}

bool trial_is_asked(void)
{
    return asked;
}

bool trial_runs(void)
{
    return step >= 0;
}

static float time_to_spend(void)
{
    const SDL_DisplayMode *mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
    float rate = settings.rate == RATE_MONITOR && mode && mode->refresh_rate > 1.0f ? mode->refresh_rate : settings.rate == RATE_UNLIMITED || settings.rate == RATE_MONITOR ? LEAST_RATE : (float)SDL_atoi(settings_rates[settings.rate]);
    return 1000.0f / SDL_clamp(rate, LEAST_RATE, MOST_RATE) * SHARE;
}

static bool is_possible(void)
{
    return effects_possible() && start_in_game() && focus_shows_world() && !settings_menu_open() && quality_edition() == EDITION_REMASTERED_PLUS;
}

static void stop(void)
{
    render9_measure(false);
    render9_hurry(false);
    quality_test_looks(NULL);
    step = -1;
    since = 0;
    measures = false;
}

static void decide(void)
{
    const float most = time_to_spend();
    int best = STRENGTH_LIGHT;
    for (int i = STRENGTH_LIGHT; i < STRENGTHS; i++)
        if (times[i] <= most)
            best = i;
    log_line("trial: %.2f ms without effects, %.2f light, %.2f medium, %.2f high, %.2f ultra, %.2f allowed: strength %d", times[0], times[1], times[2], times[3], times[4], most, best);
    settings.effects_found = best;
    settings.effects_lowered = 0;
    settings.own_effects = false;
    asked = false;
    settings_follow_effects();
    controls_save();
    notice_trial();
}

void trial_frame(void)
{
    static const int none[SCENE_LOOKS] = {0};
    bool wanted = asked || (!options.seconds && !settings.own_effects && !settings.effects_found);
    if (!wanted && step < 0)
        return;
    if (!is_possible()) {
        if (step >= 0)
            stop();
        since = 0;
        return;
    }
    Uint64 now = SDL_GetTicks();
    since = since ? since : now;
    if (step < 0) {
        if (now - since < WAITS)
            return;
        step = 0;
        since = now + WARMS;
        render9_hurry(true);
        quality_test_looks(none);
        return;
    }
    if (now < since + SETTLES)
        return;
    if (!measures) {
        measures = true;
        render9_measure(true);
        return;
    }
    if (now < since + SETTLES + MEASURES)
        return;
    render9_measure(measures = false);
    times[step++] = render9_measured();
    since = now;
    if (step < STRENGTHS) {
        quality_test_looks(settings_preset((strength_t)step));
        return;
    }
    stop();
    decide();
}
