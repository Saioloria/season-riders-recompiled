#include "measure.h"

#include <SDL3/SDL.h>
#include <stdio.h>

#include "clip.h"
#include "direct3d.h"
#include "display.h"
#include "engine.h"
#include "film.h"
#include "focus.h"
#include "input.h"
#include "hints.h"
#include "log.h"
#include "options.h"
#include "packs.h"
#include "pad_state.h"
#include "quality.h"
#include "render9.h"
#include "repeat.h"
#include "settings.h"
#include "start.h"

#define SETTLES 14
#define COUNTS 96
#define EARLY 24
#define FAR_TOO_SLOW 2.5f
#define CLOSE 1.15f
#define CARD_USUAL 0.55f
#define CARD_HIGH 0.65f
#define PROCESSOR 0.75f
#define SLOWEST 0.95f
#define SHARP 3
#define LEVELS_IN_FULL 6
#define FILM_PICTURES 72
#define FILM_WIDTH 400
#define VIEW_WIDTH 1920
#define TURN 1.0f
#define STOPS 20
#define TURNS_BEHIND 70
#define GAITS 4
#define SETS_OFF 70
#define FASTEST 10
#define TRIES 60
#define LOADS 90000
#define QUIET 6
#define CLEARS 12000
#define USUAL_RATE 60
#define HIGH_RATE 120
#define HIGH_LEAST 100.0f

typedef enum { LOOK_OLD, LOOK_NOSTALGIA, LOOK_REMASTERED, LOOKS_TRIED } look_tried_t;

typedef struct {
    float card, processor, slow;
    int times;
} result_t;

static const picture_step_t *const levels = settings_picture_steps;
static const char *const look_names[LOOKS_TRIED] = {"original", "nostalgia", "remastered"};
static float totals[COUNTS], cards[COUNTS];
static SDL_AtomicInt counted, counts;
static result_t results[SETTING_STEPS_OF_PICTURE];
static float turns = TURN;
static int small_width, steps_done;
static float processor_least;

int measure_small_width(void)
{
    return small_width;
}

static void say(const char *format, ...)
{
    char line[1400];
    va_list arguments;
    va_start(arguments, format);
    SDL_vsnprintf(line, sizeof line, format, arguments);
    va_end(arguments);
    printf("measure %s\n", line);
    fflush(stdout);
    log_line("measure: %s", line);
}

void measure_frame(void)
{
    static Uint64 last;
    Uint64 now = SDL_GetTicksNS();
    int at = SDL_GetAtomicInt(&counted);
    if (SDL_GetAtomicInt(&counts) && at < COUNTS && last) {
        float card = render9_last_time(), processor = SDL_max((float)(now - last) / 1e6f - card, 0.0f);
        cards[at] = card * SDL_max(options.card_times, 1.0f);
        totals[at] = cards[at] + processor * SDL_max(options.processor_times, 1.0f);
        SDL_SetAtomicInt(&counted, at + 1);
    }
    last = now;
}

static void press(const char *button, int pictures)
{
    input_test_pad(button, 1.0f);
    film_wait_pictures(9);
    input_test_pad(button, 0.0f);
    film_wait_pictures(pictures);
}

static bool clear_view(Uint64 late)
{
    while ((focus_active() || !focus_shows_world()) && SDL_GetTicks() < late) {
        press("a", 30);
        input_test_pad("b", 1.0f);
        film_wait_pictures(90);
        input_test_pad("b", 0.0f);
        film_wait_pictures(15);
    }
    return !focus_active() && focus_shows_world();
}

static bool enter_world(void)
{
    const Uint64 late = SDL_GetTicks() + LOADS;
    while (!start_in_game() && SDL_GetTicks() < late) {
        if (!start_asks_name()) {
            press("a", 50);
            continue;
        }
        press("start", 50);
        press("a", 10);
        press("dpright", 10);
        press("a", 10);
        press("start", 70);
    }
    if (!start_in_game())
        return false;
    for (int quiet = 0; quiet < QUIET && SDL_GetTicks() < late; quiet++) {
        if (focus_active() || !focus_shows_world())
            quiet = 0;
        clear_view(late);
        film_wait_pictures(10);
    }
    return clear_view(late);
}

static int SDLCALL by_size(const void *left, const void *right)
{
    float a = *(const float *)left, b = *(const float *)right;
    return (a > b) - (a < b);
}

static float middle(float *values, int count, float part)
{
    SDL_qsort(values, (size_t)count, sizeof *values, by_size);
    return count ? values[SDL_min((int)((float)count * part), count - 1)] : 0.0f;
}

static result_t try_picture(float allowed)
{
    static float processors[COUNTS];
    display_picture_changed();
    film_wait_pictures(SETTLES);
    render9_measure(true);
    film_wait_pictures(2);
    SDL_SetAtomicInt(&counted, 0);
    SDL_SetAtomicInt(&counts, 1);
    input_test_pad("rightx", turns);
    turns = -turns;
    for (int count = 0; (count = SDL_GetAtomicInt(&counted)) < COUNTS;) {
        film_wait_pictures(4);
        float sum = 0.0f;
        for (int i = 0; i < count; i++)
            sum += totals[i];
        if (count >= EARLY && sum / (float)count > allowed * FAR_TOO_SLOW)
            break;
    }
    SDL_SetAtomicInt(&counts, 0);
    input_test_pad("rightx", 0.0f);
    render9_measure(false);
    film_wait_pictures(2);
    int count = SDL_GetAtomicInt(&counted);
    for (int i = 0; i < count; i++)
        processors[i] = SDL_max(totals[i] - cards[i], 0.0f);
    const float processor = middle(processors, count, 0.5f);
    processor_least = processor_least > 0.0f ? SDL_min(processor_least, processor) : processor;
    return (result_t){.slow = middle(cards, count, 0.9f), .processor = processor, .card = middle(cards, count, 0.5f), .times = 1};
}

static bool card_fits(const result_t *result, int rate, float over)
{
    const float frame = 1000.0f / (float)rate * over;
    return result->card <= frame * (rate >= HIGH_RATE ? CARD_HIGH : CARD_USUAL) && result->slow <= frame * SLOWEST;
}

static bool processor_fits(int rate)
{
    return processor_least <= 1000.0f / (float)rate * PROCESSOR;
}

static int smooth_at(const result_t *result)
{
    const int rates[] = {HIGH_RATE, USUAL_RATE};
    for (size_t i = 0; i < SDL_arraysize(rates); i++)
        if (card_fits(result, rates[i], 1.0f) && processor_fits(rates[i]))
            return rates[i];
    return 0;
}

static int reached(const result_t *result)
{
    float longest = SDL_max(result->card, processor_least);
    return longest > 0.0f ? (int)(1000.0f / longest) : 0;
}

static result_t *try_level(int level, int rate, bool again)
{
    result_t *result = &results[level];
    if (result->times && !again)
        return result;
    settings.resolution = levels[level].resolution;
    settings.edges = levels[level].edges;
    say("try %d %s %s", steps_done + 1, settings_resolutions[settings.resolution], settings_edges[settings.edges]);
    result_t fresh = try_picture(1000.0f / (float)rate);
    if (!result->times || fresh.slow < result->slow || again)
        *result = (result_t){fresh.card, fresh.processor, fresh.slow, result->times + 1};
    say("step %d %s %s %.2f %.2f %.2f %d", ++steps_done, settings_resolutions[settings.resolution], settings_edges[settings.edges], result->card, result->processor, result->slow, smooth_at(result));
    return result;
}

static bool does(int level, int rate)
{
    result_t *result = try_level(level, rate, false);
    if (!card_fits(result, rate, 1.0f) && card_fits(result, rate, CLOSE) && result->times < 2)
        result = try_level(level, rate, true);
    return card_fits(result, rate, 1.0f);
}

static int find_best(int rate, int count)
{
    int best = -1, too_much = count;
    while (too_much - best > 1) {
        int half = best + (too_much - best + 1) / 2;
        if (does(half, rate))
            best = half;
        else
            too_much = half;
    }
    while (best >= 0 && !(results[best].times < 2 ? card_fits(try_level(best, rate, true), rate, 1.0f) : does(best, rate)))
        best--;
    return best;
}

static int screen_rate(void)
{
    const SDL_DisplayMode *mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
    return mode && mode->refresh_rate >= HIGH_LEAST ? HIGH_RATE : USUAL_RATE;
}

static void use_look(look_tried_t look, const char *pack)
{
    settings_use_style(look == LOOK_OLD ? STYLE_ORIGINAL : look == LOOK_REMASTERED ? STYLE_REMASTERED : STYLE_ORIGINAL_PLUS, look == LOOK_REMASTERED ? pack : "");
    settings.camera_return = RETURN_NEVER;
    quality_follow_settings();
}

static void find_look(look_tried_t look, int rate, const char *pack)
{
    SDL_zeroa(results);
    clear_view(SDL_GetTicks() + CLEARS);
    use_look(look, pack);
    say("look %s", look_names[look]);
    if (look == LOOK_OLD) {
        result_t result = try_picture(1000.0f / USUAL_RATE);
        say("found %s 0 %d %d %d", look_names[look], SDL_clamp(smooth_at(&result), USUAL_RATE, rate), reached(&result), reached(&result) >= USUAL_RATE);
        return;
    }
    const int count = options.height > ROWS_TO_ENLARGE ? LEVELS_IN_FULL : SETTING_STEPS_OF_PICTURE;
    try_level(SHARP, rate, false);
    if (!processor_fits(rate))
        rate = USUAL_RATE;
    int best = find_best(rate, count);
    if (rate > USUAL_RATE && best < SHARP)
        best = find_best(rate = USUAL_RATE, count);
    const bool enough = best >= 0 && reached(&results[best]) >= USUAL_RATE;
    best = SDL_max(best, 0);
    say("found %s %d %d %d %d", look_names[look], best + 1, rate, reached(&results[best]), enough);
    settings.resolution = levels[best].resolution;
    settings.edges = levels[best].edges;
}

static void film(void)
{
    char path[sizeof options.shots + 32];
    use_look(LOOK_NOSTALGIA, "");
    settings.resolution = levels[1].resolution;
    settings.edges = levels[2].edges;
    display_picture_changed();
    film_wait_pictures(SETTLES);
    small_width = FILM_WIDTH;
    input_test_pad("rightx", turns);
    turns = -turns;
    for (int i = 0; i < FILM_PICTURES; i++) {
        SDL_snprintf(path, sizeof path, "%s/film-%02d.bmp", options.shots, i);
        if (!direct3d_request_picture(path, NULL))
            break;
        film_wait_pictures(1);
    }
    input_test_pad("rightx", 0.0f);
    small_width = 0;
    say("film %d %s/film-", FILM_PICTURES, options.shots);
}

static void show_view(look_tried_t look, const char *pack)
{
    char path[sizeof options.shots + 32];
    clear_view(SDL_GetTicks() + CLEARS);
    use_look(look, pack);
    if (look != LOOK_OLD) {
        settings.resolution = levels[4].resolution;
        settings.edges = levels[4].edges;
    }
    display_picture_changed();
    film_wait_pictures(SETTLES);
    for (int i = 0; i < TRIES && look == LOOK_REMASTERED && packs_waiting(); i++)
        film_wait_pictures(5);
    film_wait_pictures(SETTLES);
    small_width = VIEW_WIDTH;
    SDL_snprintf(path, sizeof path, "%s/view-%s.bmp", options.shots, look_names[look]);
    if (direct3d_request_picture(path, NULL))
        say("view %s %s", look_names[look], path);
    small_width = 0;
}

static void tap(const char *button, float released)
{
    input_test_pad(button, 1.0f);
    film_wait_pictures(4);
    input_test_pad(button, released);
    film_wait_pictures(4);
}

static bool sit_on_horse(void)
{
    engine_queue(REQUEST_MOUNT, "");
    for (int i = 0; i < TRIES && !pad_state_riding(); i++)
        film_wait_pictures(5);
    if (!pad_state_riding())
        log_line("measure: the rider does not sit on the horse");
    return pad_state_riding();
}

static void set_off(void)
{
    input_test_pad("x", 1.0f);
    for (int i = 0; i < TRIES && !pad_state.standing; i++)
        film_wait_pictures(5);
    input_test_pad("x", 0.0f);
    film_wait_pictures(STOPS);
    for (int i = 0; i < TRIES && packs_waiting(); i++)
        film_wait_pictures(5);
    repeat_from_here();
    engine_queue(REQUEST_OPEN_PLACE, "");
    film_wait_pictures(5);
    tap("rightstick", 0.0f);
    film_wait_pictures(TURNS_BEHIND);
    for (int i = 0; i < GAITS; i++)
        tap("righttrigger", -1.0f);
    film_wait_pictures(SETS_OFF);
}

static bool show_ride(look_tried_t look, const char *pack)
{
    char path[sizeof options.shots + 40];
    int count = 0;
    if (look != LOOK_OLD)
        say("rides %s", look_names[look]);
    use_look(look, pack);
    settings.camera_return = RETURN_SOON;
    if (look != LOOK_OLD) {
        settings.resolution = levels[4].resolution;
        settings.edges = levels[4].edges;
    }
    display_picture_changed();
    film_wait_pictures(SETTLES);
    clip_begin();
    const Uint64 began = SDL_GetTicks();
    const unsigned frames = direct3d_frames();
    set_off();
    const Uint64 rides = SDL_GetTicks();
    const unsigned before = direct3d_frames();
    for (; count < CLIP_PICTURES; count++) {
        SDL_snprintf(path, sizeof path, "%s/ride-%s-%03d.jpg", options.shots, look_names[look], count);
        if (!direct3d_request_picture(path, NULL))
            break;
    }
    const Uint64 ends = SDL_GetTicks();
    if (!clip_end() || count < CLIP_PICTURES)
        return false;
    log_line("measure: the ride took %.1f s to begin (%u frames), %.1f s to film (%u frames), %.1f s to save", (double)(rides - began) / 1000.0, before - frames, (double)(ends - rides) / 1000.0, direct3d_frames() - before, (double)(SDL_GetTicks() - ends) / 1000.0);
    say("ride %s %d %d %s/ride-%s-", look_names[look], CLIP_PICTURES, CLIP_RATE, options.shots, look_names[look]);
    return true;
}

static int SDLCALL run(void *unused)
{
    char pack[sizeof settings.pack];
    (void)unused;
    SDL_strlcpy(pack, settings.pack, sizeof pack);
    if (!SDL_CreateDirectory(options.shots))
        log_line("cannot create %s", options.shots);
    settings.hud = HUD_OFF;
    settings.wheel_known = true;
    settings.hints = ALL_HINTS;
    settings.camera_speed = FASTEST;
    settings.autosave = false;
    settings.quality = settings.lowered = 0;
    film_count_from_here();
    if (!enter_world()) {
        char path[sizeof options.shots + 32];
        SDL_snprintf(path, sizeof path, "%s/failed.bmp", options.shots);
        direct3d_request_picture(path, NULL);
        say("failed world %d %d %d", start_in_game(), focus_active(), focus_shows_world());
        log_leave(5);
    }
    const Uint64 began = SDL_GetTicks();
    const int rate = screen_rate();
    log_line("measure: in the world after %.1f s", (double)began / 1000.0);
    film();
    find_look(LOOK_OLD, rate, pack);
    find_look(LOOK_NOSTALGIA, rate, pack);
    if (pack[0])
        find_look(LOOK_REMASTERED, rate, pack);
    clear_view(SDL_GetTicks() + CLEARS);
    say("rides %s", look_names[LOOK_OLD]);
    const bool rides = sit_on_horse();
    if (rides)
        set_off();
    for (int look = LOOK_OLD; look < (pack[0] ? LOOKS_TRIED : LOOK_REMASTERED); look++)
        if (!rides || !show_ride((look_tried_t)look, pack))
            show_view((look_tried_t)look, pack);
    say("done %.1f", (double)(SDL_GetTicks() - began) / 1000.0);
    log_leave(0);
}

bool measure_start(void)
{
    SDL_Thread *thread = SDL_CreateThread(run, "measure", NULL);
    SDL_DetachThread(thread);
    return thread != NULL;
}
