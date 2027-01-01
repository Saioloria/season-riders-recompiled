#include "rides.h"

#include <SDL3/SDL.h>

#include "log.h"
#include "pictures.h"

#define AHEAD 6
#define WORKERS 3
#define LONGEST_STEP 4
#define LATE 0.6f
#define LOOKS_AT 2.0f
#define FADES 9.0f

typedef struct {
    int number;
    bool ready;
    SDL_Surface *surface;
} frame_t;

typedef struct {
    char path[1024];
    int count, from;
    texture_t texture;
    frame_t ahead[AHEAD];
} ride_t;

static ride_t rides[WAYS];
static SDL_Thread *workers[WORKERS];
static SDL_Mutex *lock;
static SDL_Condition *changed;
static play_way_t right, wanted;
static bool stops, opened;
static int shown, step = 1, rate;
static float ahead_by, late, watched;

static SDL_Surface *read_picture(const char *path, int number)
{
    char file[1100];
    size_t size;
    SDL_snprintf(file, sizeof file, "%s%03d.jpg", path, number);
    void *data = SDL_LoadFile(file, &size);
    SDL_Surface *surface = data ? pictures_decode_from(file, data, size) : NULL;
    SDL_free(data);
    return surface;
}

static frame_t *place_of(ride_t *ride, int number)
{
    return &ride->ahead[number / step % AHEAD];
}

static bool find_work(ride_t **ride, int *number)
{
    const play_way_t both[] = {WAY_ORIGINAL, wanted};
    for (int i = 0; i < AHEAD; i++)
        for (size_t k = 0; k < SDL_arraysize(both); k++) {
            *ride = &rides[both[k]];
            *number = (*ride)->from + i * step;
            if (place_of(*ride, *number)->number != *number)
                return true;
        }
    return false;
}

static int SDLCALL work(void *unused)
{
    ride_t *ride;
    int number;
    (void)unused;
    SDL_LockMutex(lock);
    while (!stops) {
        if (!find_work(&ride, &number)) {
            SDL_WaitCondition(changed, lock);
            continue;
        }
        frame_t *picture = place_of(ride, number);
        SDL_Surface *old = picture->surface;
        *picture = (frame_t){.number = number};
        SDL_UnlockMutex(lock);
        pictures_free(old);
        SDL_Surface *surface = read_picture(ride->path, number % ride->count);
        SDL_LockMutex(lock);
        if (picture->number == number && !picture->ready) {
            picture->surface = surface;
            picture->ready = true;
        } else {
            pictures_free(surface);
        }
    }
    SDL_UnlockMutex(lock);
    return 0;
}

static void forget_ahead(void)
{
    for (int i = 0; i < WAYS; i++)
        for (int k = 0; k < AHEAD; k++) {
            pictures_free(rides[i].ahead[k].surface);
            rides[i].ahead[k] = (frame_t){.number = -1};
        }
}

bool rides_open(play_way_t way, const char *path, int count, int pictures_a_second)
{
    SDL_Surface *first = count > 0 && pictures_a_second > 0 ? read_picture(path, 0) : NULL;
    if (!first)
        return false;
    SDL_strlcpy(rides[way].path, path, sizeof rides[way].path);
    rides[way].count = count;
    rate = pictures_a_second;
    gl_upload(&rides[way].texture, first, false);
    pictures_free(first);
    return true;
}

static void begin(void)
{
    if (!lock) {
        lock = SDL_CreateMutex();
        changed = SDL_CreateCondition();
    }
    forget_ahead();
    stops = false;
    shown = 0;
    step = 1;
    ahead_by = late = watched = 0.0f;
    right = wanted;
    rides[WAY_ORIGINAL].from = rides[wanted].from = 1;
    for (int i = 0; i < WORKERS; i++)
        workers[i] = SDL_CreateThread(work, "ride", NULL);
    opened = true;
}

void rides_close(void)
{
    if (opened) {
        SDL_LockMutex(lock);
        stops = true;
        SDL_BroadcastCondition(changed);
        SDL_UnlockMutex(lock);
        for (int i = 0; i < WORKERS; i++)
            SDL_WaitThread(workers[i], NULL);
        forget_ahead();
        log_line("rides: one picture in %d was shown", step);
    }
    opened = false;
    for (int i = 0; i < WAYS; i++) {
        gl_forget(&rides[i].texture);
        rides[i] = (ride_t){0};
    }
}

static bool is_ready(play_way_t way, int number)
{
    const frame_t *picture = place_of(&rides[way], number);
    return picture->number == number && picture->ready;
}

static void take(play_way_t way, int number)
{
    frame_t *picture = place_of(&rides[way], number);
    if (picture->surface)
        gl_upload(&rides[way].texture, picture->surface, false);
    rides[way].from = number + step;
}

static void show_other_side(void)
{
    if (is_ready(wanted, shown)) {
        take(wanted, shown);
        right = wanted;
    }
}

static void go_on(float seconds)
{
    ahead_by += seconds * (float)rate;
    watched += seconds;
    if (ahead_by < (float)step)
        return;
    for (int number = shown + (int)ahead_by / step * step; number > shown; number -= step)
        if (is_ready(WAY_ORIGINAL, number) && is_ready(right, number)) {
            take(WAY_ORIGINAL, number);
            if (right != WAY_ORIGINAL)
                take(right, number);
            ahead_by = SDL_min(ahead_by - (float)(number - shown), (float)step);
            shown = number;
            return;
        }
    late += seconds;
    ahead_by = (float)step;
}

static void watch(void)
{
    if (late > LATE && step < LONGEST_STEP) {
        step *= 2;
        forget_ahead();
        rides[WAY_ORIGINAL].from = rides[right].from = shown + step;
        late = watched = 0.0f;
    } else if (watched > LOOKS_AT) {
        late = watched = 0.0f;
    }
}

void rides_update(float seconds, play_way_t way, bool stands)
{
    if (!rides[WAY_ORIGINAL].count || !rides[way].count)
        return;
    if (!opened) {
        wanted = way;
        begin();
    }
    SDL_LockMutex(lock);
    if (wanted != way) {
        wanted = way;
        rides[wanted].from = wanted == WAY_ORIGINAL ? shown + step : shown;
    }
    if (wanted != right)
        show_other_side();
    else if (!stands)
        go_on(SDL_min(seconds, 0.1f));
    watch();
    SDL_BroadcastCondition(changed);
    SDL_UnlockMutex(lock);
}

const texture_t *rides_picture(play_way_t way)
{
    return &rides[way].texture;
}

play_way_t rides_right(void)
{
    return right;
}

float rides_brightness(void)
{
    const int count = SDL_max(rides[WAY_ORIGINAL].count, 1), at = shown % count;
    return shown < count / 2 ? 1.0f : SDL_min((float)SDL_min(at + 1, count - at) / FADES, 1.0f);
}
