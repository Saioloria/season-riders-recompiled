#include "clip.h"

#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

#include "log.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#define STBI_WRITE_NO_STDIO
#include "stb_image_write.h"

#define TOP 0.25f
#define ROWS 0.50f
#define SHAPE 2.667f
#define WIDEST 1600
#define QUALITY 85
#define JOBS 8
#define WORKERS 6
#define CHANNELS 3

typedef enum { JOB_FREE, JOB_WAITS, JOB_RUNS } job_state_t;

typedef struct {
    job_state_t state;
    uint8_t *pixels;
    size_t size;
    int width, height;
    char path[1100];
} job_t;

typedef struct {
    uint8_t *bytes;
    size_t length, room;
} output_t;

static job_t jobs[JOBS];
static SDL_Thread *workers[WORKERS];
static SDL_Mutex *lock;
static SDL_Condition *changed;
static SDL_AtomicInt runs;
static bool stops, failed;

bool clip_runs(void)
{
    return SDL_GetAtomicInt(&runs) != 0;
}

static void collect(void *context, void *data, int size)
{
    output_t *output = context;
    if (output->length + (size_t)size > output->room) {
        size_t room = SDL_max(output->room * 2, output->length + (size_t)size);
        uint8_t *bytes = realloc(output->bytes, room);
        if (!bytes)
            return;
        output->bytes = bytes;
        output->room = room;
    }
    memcpy(output->bytes + output->length, data, (size_t)size);
    output->length += (size_t)size;
}

static void add_row(const uint8_t *from, int width, float *to, int wide, float weight)
{
    const float step = (float)width / (float)wide;
    for (int x = 0; x < wide; x++) {
        const float left = (float)x * step, right = SDL_min(left + step, (float)width);
        float *sum = to + x * CHANNELS;
        for (int at = (int)left; (float)at < right; at++) {
            const float part = (SDL_min(right, (float)at + 1.0f) - SDL_max(left, (float)at)) * weight;
            const uint8_t *pixel = from + at * 4;
            sum[0] += (float)pixel[2] * part;
            sum[1] += (float)pixel[1] * part;
            sum[2] += (float)pixel[0] * part;
        }
    }
}

static bool shrink(const job_t *job, uint8_t *to, int wide, int high)
{
    const float step = (float)job->height / (float)high, area = step * (float)job->width / (float)wide;
    float *row = malloc((size_t)wide * CHANNELS * sizeof *row);
    if (!row)
        return false;
    for (int y = 0; y < high; y++) {
        const float top = (float)y * step, bottom = SDL_min(top + step, (float)job->height);
        memset(row, 0, (size_t)wide * CHANNELS * sizeof *row);
        for (int at = (int)top; (float)at < bottom; at++)
            add_row(job->pixels + (size_t)at * (size_t)job->width * 4, job->width, row, wide, SDL_min(bottom, (float)at + 1.0f) - SDL_max(top, (float)at));
        for (int i = 0; i < wide * CHANNELS; i++)
            *to++ = (uint8_t)SDL_min(row[i] / area + 0.5f, 255.0f);
    }
    free(row);
    return true;
}

static bool save(const job_t *job)
{
    const int wide = SDL_min(job->width, WIDEST), high = SDL_max((int)((float)job->height * (float)wide / (float)job->width + 0.5f), 1);
    uint8_t *small = malloc((size_t)wide * (size_t)high * CHANNELS);
    output_t output = {0};
    bool done = small && shrink(job, small, wide, high) && stbi_write_jpg_to_func(collect, &output, wide, high, CHANNELS, small, QUALITY) && output.length;
    done = done && SDL_SaveFile(job->path, output.bytes, output.length);
    free(output.bytes);
    free(small);
    return done;
}

static job_t *find_job(job_state_t state)
{
    for (int i = 0; i < JOBS; i++)
        if (jobs[i].state == state)
            return &jobs[i];
    return NULL;
}

static int SDLCALL work(void *unused)
{
    job_t *job;
    (void)unused;
    SDL_LockMutex(lock);
    for (;;) {
        while (!(job = find_job(JOB_WAITS)) && !stops)
            SDL_WaitCondition(changed, lock);
        if (!job)
            break;
        job->state = JOB_RUNS;
        SDL_UnlockMutex(lock);
        bool done = save(job);
        SDL_LockMutex(lock);
        failed |= !done;
        job->state = JOB_FREE;
        SDL_BroadcastCondition(changed);
    }
    SDL_UnlockMutex(lock);
    return 0;
}

void clip_begin(void)
{
    if (!lock) {
        lock = SDL_CreateMutex();
        changed = SDL_CreateCondition();
    }
    stops = failed = false;
    for (int i = 0; i < WORKERS; i++)
        workers[i] = SDL_CreateThread(work, "clip", NULL);
    SDL_SetAtomicInt(&runs, 1);
}

bool clip_shrink(unsigned *width, unsigned *height)
{
    const float wide = SDL_min((float)*width, (float)*height * ROWS * SHAPE);
    if (wide <= (float)WIDEST)
        return false;
    *width = (unsigned)((float)*width * WIDEST / wide + 0.5f);
    *height = (unsigned)((float)*height * WIDEST / wide + 0.5f);
    return true;
}

bool clip_add(const char *path, const uint8_t *pixels, int pitch, int width, int height)
{
    const int high = (int)((float)height * ROWS), wide = SDL_min(width, (int)((float)high * SHAPE)), top = (int)((float)height * TOP), left = (width - wide) / 2;
    const size_t size = (size_t)wide * (size_t)high * 4;
    job_t *job;
    SDL_LockMutex(lock);
    while (!(job = find_job(JOB_FREE)))
        SDL_WaitCondition(changed, lock);
    job->state = JOB_RUNS;
    SDL_UnlockMutex(lock);
    if (job->size < size) {
        free(job->pixels);
        job->pixels = malloc(size);
        job->size = job->pixels ? size : 0;
    }
    if (job->pixels)
        for (int y = 0; y < high; y++)
            memcpy(job->pixels + (size_t)y * (size_t)wide * 4, pixels + (size_t)(top + y) * (size_t)pitch + (size_t)left * 4, (size_t)wide * 4);
    job->width = wide;
    job->height = high;
    SDL_strlcpy(job->path, path, sizeof job->path);
    SDL_LockMutex(lock);
    job->state = job->pixels ? JOB_WAITS : JOB_FREE;
    failed |= !job->pixels;
    SDL_BroadcastCondition(changed);
    SDL_UnlockMutex(lock);
    return true;
}

bool clip_end(void)
{
    SDL_SetAtomicInt(&runs, 0);
    SDL_LockMutex(lock);
    stops = true;
    SDL_BroadcastCondition(changed);
    SDL_UnlockMutex(lock);
    for (int i = 0; i < WORKERS; i++)
        SDL_WaitThread(workers[i], NULL);
    for (int i = 0; i < JOBS; i++) {
        free(jobs[i].pixels);
        jobs[i] = (job_t){0};
    }
    if (failed)
        log_line("a picture of the clip is missing: %s", SDL_GetError());
    return !failed;
}
