#include "medals.h"

#include <math.h>
#include <string.h>

#include "grid.h"
#include "sharpen.h"

#define EDGE 8
#define CLEAR 140
#define EMPTY 128
#define GREY 34
#define CRUMB 60
#define RIM 2
#define NEAREST 4
#define PALE_RANGE 120
#define PALE_LIGHT 62
#define LINE 1.55f

static const Uint8 ink[3] = {52, 26, 8};

static bool is_shadow(const Uint8 *pixel)
{
    int light = SDL_max(pixel[0], SDL_max(pixel[1], pixel[2])), dark = SDL_min(pixel[0], SDL_min(pixel[1], pixel[2]));
    return pixel[3] < CLEAR || (light - dark < GREY && !(light < 40 && pixel[3] > 247));
}

static bool *find_medal(const SDL_Surface *original)
{
    static const int ways[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    int width = original->w, height = original->h, size = 0;
    bool *keep = SDL_malloc((size_t)width * height * sizeof *keep);
    int *found = SDL_malloc((size_t)width * height * sizeof *found);
    if (!keep || !found) {
        SDL_free(keep);
        SDL_free(found);
        return NULL;
    }
    for (int i = 0; i < width * height; i++) {
        int x = i % width, y = i / width;
        const Uint8 *pixel = grid_pixel(original, x, y);
        bool border = !x || !y || x == width - 1 || y == height - 1;
        keep[i] = !(is_shadow(pixel) && (border || pixel[3] < EMPTY));
        if (!keep[i])
            found[size++] = i;
    }
    for (int i = 0; i < size; i++) {
        for (int way = 0; way < 4; way++) {
            int x = found[i] % width + ways[way][0], y = found[i] / width + ways[way][1], next = y * width + x;
            if (x < 0 || y < 0 || x >= width || y >= height || !keep[next] || !is_shadow(grid_pixel(original, x, y)))
                continue;
            keep[next] = false;
            found[size++] = next;
        }
    }
    SDL_free(found);
    grid_drop_small(keep, width, height, CRUMB);
    return keep;
}

static bool is_kept(const bool *keep, int size, int x, int y)
{
    return x >= 0 && y >= 0 && x < size && y < size && keep[y * size + x];
}

static bool is_core(const bool *keep, int size, int x, int y)
{
    for (int dy = -RIM; dy <= RIM; dy++)
        for (int dx = -RIM; dx <= RIM; dx++)
            if (SDL_abs(dx) + SDL_abs(dy) <= RIM && !is_kept(keep, size, x + dx, y + dy))
                return false;
    return true;
}

static const Uint8 *nearest(const SDL_Surface *original, const bool *keep, int x, int y, bool core, float *distance)
{
    const Uint8 *best = NULL;
    *distance = NEAREST + 1.0f;
    for (int dy = -NEAREST; dy <= NEAREST; dy++) {
        for (int dx = -NEAREST; dx <= NEAREST; dx++) {
            float away = sqrtf((float)(dx * dx + dy * dy));
            if (away >= *distance || !is_kept(keep, original->w, x + dx, y + dy) || (core && !is_core(keep, original->w, x + dx, y + dy)))
                continue;
            *distance = away;
            best = grid_pixel(original, x + dx, y + dy);
        }
    }
    return best;
}

static bool is_pale(const Uint8 *pixel)
{
    int light = SDL_max(pixel[0], SDL_max(pixel[1], pixel[2])), dark = SDL_min(pixel[0], SDL_min(pixel[1], pixel[2]));
    return light - dark < PALE_RANGE && (pixel[0] + pixel[1] + pixel[2]) / 3 > PALE_LIGHT;
}

static void prepare(const SDL_Surface *original, const bool *keep, bool pale_rim, SDL_Surface *colors, SDL_Surface *shape)
{
    int size = original->w;
    for (int y = 0; y < colors->h; y++) {
        for (int x = 0; x < colors->w; x++) {
            int at_x = x - EDGE, at_y = y - EDGE;
            float distance = 0.0f, faded;
            bool kept = is_kept(keep, size, at_x, at_y);
            const Uint8 *from = kept ? grid_pixel(original, at_x, at_y) : nearest(original, keep, at_x, at_y, false, &distance);
            if (kept && pale_rim && is_pale(from) && !is_core(keep, size, at_x, at_y)) {
                const Uint8 *inner = nearest(original, keep, at_x, at_y, true, &distance);
                from = inner ? inner : from;
                distance = 0.0f;
            }
            faded = from ? SDL_clamp((distance - 1.0f) / 3.0f, 0.0f, 1.0f) : 1.0f;
            Uint8 *color = grid_pixel(colors, x, y), *mask = grid_pixel(shape, x, y);
            for (int c = 0; c < 3; c++) {
                color[c] = (Uint8)((from ? (float)from[c] : 0.0f) * (1.0f - faded) + (float)ink[c] * faded);
                mask[c] = kept ? 255 : 0;
            }
            color[3] = mask[3] = 255;
        }
    }
}

static float distance_to(const float *shape, int size, int x, int y, int reach)
{
    float best = (float)(reach * reach);
    for (int dy = -reach; dy <= reach; dy++) {
        for (int dx = -reach; dx <= reach; dx++) {
            int at_x = x + dx, at_y = y + dy;
            if (at_x >= 0 && at_y >= 0 && at_x < size && at_y < size && shape[at_y * size + at_x] >= 0.5f)
                best = SDL_min(best, (float)(dx * dx + dy * dy));
        }
    }
    return sqrtf(best);
}

static bool outline(SDL_Surface *colors, const SDL_Surface *mask, float scale)
{
    int size = colors->w, reach = (int)ceilf(scale * LINE + 2.0f);
    float *shape = SDL_malloc((size_t)size * size * sizeof *shape);
    if (!shape)
        return false;
    for (int i = 0; i < size * size; i++)
        shape[i] = (float)grid_pixel(mask, i % size, i / size)[0] / 255.0f;
    grid_blur(shape, size, size, scale * 0.75f);
    for (int i = 0; i < size * size; i++)
        shape[i] = grid_step(shape[i], 0.5f, scale > 1.0f ? 14.0f : 3.0f);
    for (int i = 0; i < size * size; i++) {
        Uint8 *pixel = grid_pixel(colors, i % size, i / size);
        float inside = shape[i], line = inside >= 0.5f ? 1.0f : SDL_clamp((scale * LINE - distance_to(shape, size, i % size, i / size, reach)) / 2.0f + 0.5f, 0.0f, 1.0f);
        for (int c = 0; c < 3; c++)
            pixel[c] = (Uint8)((float)pixel[c] * inside + (float)ink[c] * (1.0f - inside));
        pixel[3] = (Uint8)(SDL_max(line, inside) * 255.0f);
    }
    SDL_free(shape);
    return true;
}

static SDL_Surface *enlarge(SDL_Surface *surface, SDL_AtomicInt *stop)
{
    SDL_Surface *large = sharpen(surface, stop);
    SDL_DestroySurface(surface);
    return large;
}

SDL_Surface *medals_clean(const SDL_Surface *original, bool pale_rim, bool large, SDL_AtomicInt *stop)
{
    int size = original->w + 2 * EDGE;
    bool *keep = original->w == original->h ? find_medal(original) : NULL;
    SDL_Surface *colors = SDL_CreateSurface(size, size, SDL_PIXELFORMAT_ABGR8888), *shape = SDL_CreateSurface(size, size, SDL_PIXELFORMAT_ABGR8888);
    bool ok = keep && colors && shape;
    if (ok)
        prepare(original, keep, pale_rim, colors, shape);
    if (ok && large) {
        colors = enlarge(colors, stop);
        shape = enlarge(shape, stop);
        ok = colors && shape;
    }
    ok = ok && outline(colors, shape, large ? (float)SHARPEN_TIMES : 1.0f);
    SDL_free(keep);
    SDL_DestroySurface(shape);
    if (ok)
        return colors;
    SDL_DestroySurface(colors);
    return NULL;
}

SDL_FPoint medals_tip(const SDL_Surface *medal)
{
    for (int y = 0; y < medal->h; y++) {
        int count = 0, sum = 0;
        for (int x = 0; x < medal->w; x++) {
            if (grid_pixel(medal, x, y)[3] < EMPTY)
                continue;
            count++;
            sum += x;
        }
        if (count)
            return (SDL_FPoint){(float)sum / (float)count / (float)medal->w, (float)y / (float)medal->h};
    }
    return (SDL_FPoint){0.5f, 0.0f};
}
