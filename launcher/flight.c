#include "flight.h"

#include <math.h>

#include "gl.h"
#include "log.h"
#include "pictures.h"

#define FRAMES 54
#define SHUTTER 0.005f
#define RATE 30.0f
#define AHEAD 9
#define WORKERS 3
#define START 0.40f
#define END 1.90f
#define SPEED_UP 2.3f
#define FOCUS (30.2f / 36.0f)
#define LEFT 0.10f
#define RIGHT 1.13f
#define BOTTOM 1.40f
#define TOP 2.13f

typedef struct {
    float x, away, height, shift;
} pose_t;

typedef struct {
    SDL_Surface *room, *day;
    SDL_AtomicInt ready;
} frame_t;

static frame_t frames[FRAMES];
static SDL_Thread *workers[WORKERS];
static SDL_AtomicInt next_frame, needed, stopping;
static texture_t room[2], day[2];
static int shown[2] = {-1, -1}, late;

static float smooth(float value)
{
    value = SDL_clamp(value, 0.0f, 1.0f);
    return value * value * (3.0f - 2.0f * value);
}

static pose_t pose_at(float seconds)
{
    float along = SDL_clamp((seconds - START) / (END - START), 0.0f, 1.0f);
    return (pose_t){0.615f * smooth(along / 0.82f), 2.97f - 3.24f * powf(along, SPEED_UP), 1.75f + 0.015f * smooth(along),
                    -0.0445f * (1.0f - smooth(along / 0.9f))};
}

static int SDLCALL decode(void *unused)
{
    char name[32];
    (void)unused;
    for (int i; (i = SDL_AddAtomicInt(&next_frame, 1)) < FRAMES;) {
        while (i > SDL_GetAtomicInt(&needed) + AHEAD && !SDL_GetAtomicInt(&stopping))
            SDL_Delay(2);
        if (SDL_GetAtomicInt(&stopping))
            break;
        SDL_snprintf(name, sizeof name, "flight/room-%02d.jpg", i);
        frames[i].room = pictures_decode(name);
        SDL_snprintf(name, sizeof name, "flight/day-%02d.jpg", i);
        frames[i].day = pictures_decode(name);
        SDL_SetAtomicInt(&frames[i].ready, frames[i].room && frames[i].day);
    }
    return 0;
}

static void forget(frame_t *frame)
{
    pictures_free(frame->room);
    pictures_free(frame->day);
    frame->room = frame->day = NULL;
    SDL_SetAtomicInt(&frame->ready, 0);
}

void flight_begin(void)
{
    flight_end();
    late = 0;
    SDL_SetAtomicInt(&stopping, 0);
    SDL_SetAtomicInt(&next_frame, 0);
    SDL_SetAtomicInt(&needed, 0);
    shown[0] = shown[1] = -1;
    for (int i = 0; i < WORKERS; i++)
        workers[i] = SDL_CreateThread(decode, "flight", NULL);
}

void flight_end(void)
{
    if (workers[0])
        log_line("ride through the window: %d late pictures", late);
    SDL_SetAtomicInt(&stopping, 1);
    for (int i = 0; i < WORKERS; i++) {
        SDL_WaitThread(workers[i], NULL);
        workers[i] = NULL;
    }
    for (int i = 0; i < FRAMES; i++)
        forget(&frames[i]);
}

bool flight_can_start(void)
{
    return SDL_GetAtomicInt(&frames[0].ready) && SDL_GetAtomicInt(&frames[1].ready);
}

void flight_show(float seconds)
{
    int first = SDL_min((int)(seconds * RATE), FRAMES - 2);
    SDL_SetAtomicInt(&needed, first);
    for (int i = first; i < first + 2; i++) {
        if (shown[i % 2] == i)
            continue;
        if (!SDL_GetAtomicInt(&frames[i].ready)) {
            late++;
            continue;
        }
        gl_upload(&room[i % 2], frames[i].room, false);
        gl_upload(&day[i % 2], frames[i].day, false);
        shown[i % 2] = i;
        forget(&frames[i]);
    }
}

static void bind_pose(const char *name, float seconds)
{
    pose_t pose = pose_at(seconds);
    const float values[] = {pose.x, pose.away, pose.height, pose.shift};
    gl_numbers(name, 4, 1, values);
}

void flight_bind(float seconds, int first_unit)
{
    float at = SDL_min(seconds * RATE, (float)FRAMES - 1.001f), part = at - floorf(at);
    int first = (int)at % 2;
    gl_bind("room0", first_unit, &room[first]);
    gl_bind("day0", first_unit + 1, &day[first]);
    gl_bind("room1", first_unit + 2, &room[1 - first]);
    gl_bind("day1", first_unit + 3, &day[1 - first]);
    bind_pose("before", seconds - SHUTTER / 2);
    bind_pose("now", seconds);
    bind_pose("after", seconds + SHUTTER / 2);
    bind_pose("rest", 0.0f);
    bind_pose("pose0", (float)shown[first] / RATE);
    bind_pose("pose1", (float)shown[1 - first] / RATE);
    gl_number("part", part);
}

SDL_FRect flight_opening(float seconds)
{
    const pose_t pose = pose_at(seconds);
    if (pose.away < 0.15f)
        return (SDL_FRect){0, 0, 1, 1};
    float scale = FOCUS / pose.away, tall = scale * 16.0f / 9.0f, middle = 0.5f + pose.shift * 16.0f / 9.0f;
    float left = SDL_clamp(0.5f + (LEFT - pose.x) * scale, 0.0f, 1.0f), right = SDL_clamp(0.5f + (RIGHT - pose.x) * scale, 0.0f, 1.0f);
    float top = SDL_clamp(middle + (pose.height - TOP) * tall, 0.0f, 1.0f), bottom = SDL_clamp(middle + (pose.height - BOTTOM) * tall, 0.0f, 1.0f);
    return (SDL_FRect){left, top, right - left, bottom - top};
}
