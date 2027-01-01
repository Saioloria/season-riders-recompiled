#include "photo.h"

#include <SDL3/SDL.h>
#include <string.h>

#include "discord.h"
#include "log.h"
#include "notice.h"
#include "options.h"

#define FOLDER "Season Riders Recompiled"
#define SAME_SECOND 100

typedef enum { PHOTO_NONE, PHOTO_ASKED, PHOTO_DRAWN, PHOTO_SAVES, PHOTO_SAVED, PHOTO_FAILED } photo_state_t;

static SDL_AtomicInt state;
static bool hides;
static SDL_Surface *taken;
static char path[1100];

static bool is_now(photo_state_t wanted)
{
    return SDL_GetAtomicInt(&state) == (int)wanted;
}

void photo_ask(bool only_world)
{
    if (!is_now(PHOTO_NONE))
        return;
    hides = only_world;
    SDL_SetAtomicInt(&state, PHOTO_ASKED);
}

bool photo_hides(void)
{
    return hides && is_now(PHOTO_DRAWN);
}

bool photo_is_due(void)
{
    return is_now(PHOTO_DRAWN);
}

static bool find_path(void)
{
    char folder[768], name[96];
    SDL_Time now;
    SDL_DateTime date;
    const char *pictures = options.seconds ? NULL : SDL_GetUserFolder(SDL_FOLDER_PICTURES), *game = discord_game_name(options.game);
    if (pictures)
        SDL_snprintf(folder, sizeof folder, "%s%s", pictures, FOLDER);
    else
        SDL_snprintf(folder, sizeof folder, "%s/Pictures", options.user);
    if (!SDL_CreateDirectory(folder) || !SDL_GetCurrentTime(&now) || !SDL_TimeToDateTime(now, &date, true))
        return false;
    SDL_snprintf(name, sizeof name, "%s %04d-%02d-%02d %02d-%02d-%02d", *game ? game : FOLDER, date.year, date.month, date.day, date.hour, date.minute, date.second);
    for (int i = 1; i < SAME_SECOND; i++) {
        SDL_snprintf(path, sizeof path, i > 1 ? "%s/%s %d.png" : "%s/%s.png", folder, name, i);
        if (!SDL_GetPathInfo(path, NULL))
            return true;
    }
    return false;
}

static int SDLCALL save(void *unused)
{
    (void)unused;
    SDL_IOStream *file = SDL_IOFromDynamicMem();
    bool ok = file && SDL_SavePNG_IO(taken, file, false);
    const void *bytes = ok ? SDL_GetPointerProperty(SDL_GetIOProperties(file), SDL_PROP_IOSTREAM_DYNAMIC_MEMORY_POINTER, NULL) : NULL;
    ok = bytes && SDL_SaveFile(path, bytes, (size_t)SDL_GetIOSize(file));
    log_line("photo %s: %s", path, ok ? "ok" : SDL_GetError());
    if (file)
        SDL_CloseIO(file);
    SDL_DestroySurface(taken);
    taken = NULL;
    SDL_SetAtomicInt(&state, ok ? PHOTO_SAVED : PHOTO_FAILED);
    return 0;
}

bool photo_take(const uint8_t *pixels, int pitch, int width, int height)
{
    SDL_SetAtomicInt(&state, PHOTO_SAVES);
    taken = find_path() ? SDL_CreateSurface(width, height, SDL_PIXELFORMAT_XRGB8888) : NULL;
    for (int y = 0; taken && y < height; y++)
        memcpy((uint8_t *)taken->pixels + (size_t)y * (size_t)taken->pitch, pixels + (size_t)y * (size_t)pitch, (size_t)width * 4);
    SDL_Thread *thread = taken ? SDL_CreateThread(save, "photo", NULL) : NULL;
    if (!thread) {
        log_line("no photo: %s", SDL_GetError());
        SDL_DestroySurface(taken);
        taken = NULL;
        SDL_SetAtomicInt(&state, PHOTO_FAILED);
        return false;
    }
    SDL_DetachThread(thread);
    return true;
}

void photo_frame(void)
{
    if (is_now(PHOTO_ASKED)) {
        SDL_SetAtomicInt(&state, PHOTO_DRAWN);
        return;
    }
    if (is_now(PHOTO_DRAWN))
        SDL_SetAtomicInt(&state, PHOTO_FAILED);
    if (!is_now(PHOTO_SAVED) && !is_now(PHOTO_FAILED))
        return;
    notice_photo(is_now(PHOTO_SAVED));
    SDL_SetAtomicInt(&state, PHOTO_NONE);
}
