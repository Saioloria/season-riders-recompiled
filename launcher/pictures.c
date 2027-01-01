#include "pictures.h"

#include "log.h"

#pragma warning(push, 0)
#define STBI_NO_STDIO
#include "stb_image.h"
#pragma warning(pop)

#define WORKERS 4

typedef struct {
    picture_t *pictures;
    int count;
    SDL_AtomicInt next, failed;
} job_t;

static pictures_source_t source;

void pictures_from(pictures_source_t wanted)
{
    source = wanted;
}

void *pictures_read(const char *file, size_t *size)
{
    if (source)
        return source(file, size);
    char path[1024];
    SDL_snprintf(path, sizeof path, "%slauncher/%s", SDL_GetBasePath(), file);
    void *data = SDL_LoadFile(path, size);
    if (!data)
        log_line("%s", SDL_GetError());
    return data;
}

SDL_Surface *pictures_decode_from(const char *file, const void *data, size_t size)
{
    int width, height, channels;
    stbi_uc *pixels = stbi_load_from_memory(data, (int)size, &width, &height, &channels, 4);
    if (!pixels) {
        log_line("%s: %s", file, stbi_failure_reason());
        return NULL;
    }
    return SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_ABGR8888, pixels, width * 4);
}

SDL_Surface *pictures_decode(const char *file)
{
    size_t size;
    void *data = pictures_read(file, &size);
    SDL_Surface *surface = data ? pictures_decode_from(file, data, size) : NULL;
    SDL_free(data);
    return surface;
}

void pictures_free(SDL_Surface *surface)
{
    if (!surface)
        return;
    stbi_image_free(surface->pixels);
    SDL_DestroySurface(surface);
}

static int SDLCALL work(void *data)
{
    job_t *job = data;
    for (int i; (i = SDL_AddAtomicInt(&job->next, 1)) < job->count;) {
        job->pictures[i].surface = pictures_decode(job->pictures[i].file);
        if (!job->pictures[i].surface)
            SDL_SetAtomicInt(&job->failed, 1);
    }
    return 0;
}

bool pictures_load(picture_t *pictures, int count)
{
    job_t job = {.pictures = pictures, .count = count};
    SDL_Thread *threads[WORKERS];
    for (int i = 0; i < WORKERS; i++)
        threads[i] = SDL_CreateThread(work, "pictures", &job);
    work(&job);
    for (int i = 0; i < WORKERS; i++)
        SDL_WaitThread(threads[i], NULL);
    for (int i = 0; i < count; i++) {
        SDL_Surface *surface = pictures[i].surface;
        if (!surface || !pictures[i].texture)
            continue;
        gl_upload(pictures[i].texture, surface, !pictures[i].solid);
        pictures_free(surface);
        pictures[i].surface = NULL;
    }
    return !SDL_GetAtomicInt(&job.failed);
}
