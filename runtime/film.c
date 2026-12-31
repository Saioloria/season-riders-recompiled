#include "film.h"

#include <SDL3/SDL.h>
#include <windows.h>

#include "log.h"
#include "options.h"

#define USUAL_RATE 60
#define ON_FOR (1000 * SDL_NS_PER_SECOND)
#define LOADED (600 * SDL_NS_PER_SECOND)
#define ASLEEP (5 * SDL_NS_PER_SECOND)

static SDL_AtomicInt left;
static SDL_AtomicInt shown;
static int number;
static uint64_t began, behind, wakes;
static SDL_AtomicInt waits, counts;

static int rate(void)
{
    return options.frame_rate ? (int)options.frame_rate : USUAL_RATE;
}

bool film_counts(void)
{
    return SDL_GetAtomicInt(&counts) != 0;
}

static uint64_t at_picture(int picture)
{
    if (film_counts())
        return ON_FOR + LOADED + (uint64_t)picture * SDL_NS_PER_SECOND / (uint64_t)rate();
    return began + (uint64_t)picture * SDL_NS_PER_SECOND / (uint64_t)rate();
}

void film_count_from_here(void)
{
    if (film_counts())
        return;
    SDL_SetAtomicInt(&shown, 0);
    SDL_SetAtomicInt(&counts, 1);
}

bool film_runs(void)
{
    return SDL_GetAtomicInt(&left) > 0;
}

uint64_t film_nanoseconds(void)
{
    return film_counts() || film_runs() ? at_picture(SDL_GetAtomicInt(&shown)) : ON_FOR + SDL_GetTicksNS() - behind;
}

void film_skip_gap(void)
{
    static uint64_t last;
    uint64_t now = SDL_GetTicksNS();
    if (last && now - last > ASLEEP && !film_counts() && !film_runs()) {
        behind += now - last;
        log_line("clock: %.1f seconds without a picture do not count", (double)(now - last) / SDL_NS_PER_SECOND);
    }
    last = now;
}

uint32_t film_ticks(void)
{
    return (uint32_t)(film_nanoseconds() / SDL_NS_PER_MS);
}

void film_start(float seconds)
{
    if (film_runs() || !options.shots[0])
        return;
    if (!film_counts()) {
        began = film_nanoseconds();
        SDL_SetAtomicInt(&shown, 0);
    }
    SDL_SetAtomicInt(&left, (int)(seconds * (float)rate() + 0.5f));
}

int film_number(void)
{
    return number;
}

const char *film_picture(void)
{
    static char path[sizeof options.shots + 32];
    SDL_snprintf(path, sizeof path, "%s/film", options.shots);
    if (!number && !SDL_CreateDirectory(path))
        log_line("cannot create %s", path);
    SDL_snprintf(path, sizeof path, "%s/film/film-%05d.bmp", options.shots, number++);
    return path;
}

void film_wait(uint64_t until)
{
    if (film_nanoseconds() >= until)
        return;
    wakes = until;
    SDL_SetAtomicInt(&waits, 1);
    while (film_nanoseconds() < until)
        SDL_DelayNS(50000);
    SDL_SetAtomicInt(&waits, 0);
}

void film_wait_pictures(int count)
{
    film_wait(at_picture(SDL_GetAtomicInt(&shown) + count));
}

static void let_script_act(void)
{
    while (!SDL_GetAtomicInt(&waits) || wakes <= film_nanoseconds())
        SDL_DelayNS(20000);
}

void film_next(void)
{
    uint64_t now = at_picture(SDL_AddAtomicInt(&shown, 1) + 1);
    if (SDL_GetAtomicInt(&left) == 1) {
        behind = ON_FOR + SDL_GetTicksNS() - now;
        log_line("film: %d pictures, %d a second", number, rate());
    }
    if (film_runs())
        SDL_AddAtomicInt(&left, -1);
    if (film_counts())
        let_script_act();
}
