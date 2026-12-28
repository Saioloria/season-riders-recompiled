#include "film.h"

#include <SDL3/SDL.h>
#include <windows.h>

#include "log.h"
#include "options.h"

#define USUAL_RATE 60

static SDL_AtomicInt left;
static int shown, number;
static uint64_t began, behind;

static int rate(void)
{
    return options.frame_rate ? (int)options.frame_rate : USUAL_RATE;
}

static uint64_t at_picture(int picture)
{
    return began + (uint64_t)picture * SDL_NS_PER_SECOND / (uint64_t)rate();
}

bool film_runs(void)
{
    return SDL_GetAtomicInt(&left) > 0;
}

uint64_t film_nanoseconds(void)
{
    return film_runs() ? at_picture(shown) : SDL_GetTicksNS() - behind;
}

uint32_t film_ticks(void)
{
    return (uint32_t)(film_nanoseconds() / SDL_NS_PER_MS);
}

void film_start(float seconds)
{
    if (film_runs() || !options.shots[0])
        return;
    began = film_nanoseconds();
    shown = 0;
    SDL_SetAtomicInt(&left, (int)(seconds * (float)rate() + 0.5f));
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

void film_next(void)
{
    uint64_t now = at_picture(++shown);
    if (SDL_GetAtomicInt(&left) == 1) {
        behind = SDL_GetTicksNS() - now;
        log_line("film: %d pictures, %d a second", number, rate());
    }
    SDL_AddAtomicInt(&left, -1);
}
