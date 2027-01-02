#include "prompts.h"

#include <string.h>

#include "log.h"
#include "prompt_files.h"
#include "settings.h"

#define SOLID 128
#define DARK 24
#define UNUSED 110
#define LARGEST 128

static Uint8 *pixel_at(const SDL_Surface *surface, int x, int y)
{
    return (Uint8 *)surface->pixels + y * surface->pitch + x * 4;
}

static void mark_outside(const SDL_Surface *surface, bool *outside)
{
    bool changed = true;
    int width = surface->w, height = surface->h;
    while (changed) {
        changed = false;
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++) {
                bool edge = !x || !y || x == width - 1 || y == height - 1;
                if (outside[y * width + x] || pixel_at(surface, x, y)[3] >= SOLID)
                    continue;
                if (!edge && !outside[y * width + x - 1] && !outside[y * width + x + 1] &&
                    !outside[(y - 1) * width + x] && !outside[(y + 1) * width + x])
                    continue;
                outside[y * width + x] = changed = true;
            }
    }
}

static void make_solid(SDL_Surface *surface, bool white, bool has_unused_parts)
{
    static bool outside[LARGEST * LARGEST];
    if (surface->w > LARGEST || surface->h > LARGEST)
        return;
    memset(outside, 0, sizeof outside);
    mark_outside(surface, outside);
    for (int y = 0; y < surface->h; y++)
        for (int x = 0; x < surface->w; x++) {
            Uint8 *pixel = pixel_at(surface, x, y);
            bool colored = SDL_max(pixel[0], SDL_max(pixel[1], pixel[2])) - SDL_min(pixel[0], SDL_min(pixel[1], pixel[2])) > DARK;
            for (int c = 0; c < 3 && white; c++)
                pixel[c] = has_unused_parts && !colored ? UNUSED : 255;
            if (outside[y * surface->w + x])
                continue;
            for (int c = 0; c < 3; c++)
                pixel[c] = (Uint8)(DARK + (pixel[c] - DARK) * pixel[3] / 255);
            pixel[3] = 255;
        }
}

static SDL_Surface *read_picture(const prompt_file_t *file)
{
    SDL_Surface *loaded = SDL_LoadPNG_IO(SDL_IOFromConstMem(file->data, file->size), true);
    SDL_Surface *surface = loaded ? SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_ARGB8888) : NULL;
    SDL_DestroySurface(loaded);
    bool ours = !strncmp(file->name, "wheel_", 6) || !strncmp(file->name, "bar_", 4);
    if (surface && !ours)
        make_solid(surface, settings.white_buttons, strstr(file->name, "dpad") != NULL);
    else if (!surface)
        log_line("picture %s: %s", file->name, SDL_GetError());
    return surface;
}

static const prompt_file_t *find_file(const char *name)
{
    for (int i = 0; prompt_files[i].name; i++)
        if (!strcmp(prompt_files[i].name, name))
            return &prompt_files[i];
    return NULL;
}

SDL_Surface *prompts_picture(const char *name)
{
    char other[48];
    const prompt_file_t *file = find_file(name);
    const char *back = strstr(name, "left_back_") ? strstr(name, "left_back_") : strstr(name, "right_back_");
    SDL_snprintf(other, sizeof other, "steam_%s", back ? back : "");
    if (!file && back)
        file = find_file(other);
    if (file)
        return read_picture(file);
    log_line("there is no picture %s", name);
    return NULL;
}
