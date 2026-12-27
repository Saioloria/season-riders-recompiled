#include "enlarge.h"

#include <stdlib.h>
#include <string.h>

#define BORDER 16
#define SEEN 8
#define SPREAD 12
#define LARGEST 2048
#define SEAM 1.6f

static const Uint8 *at(const Uint8 *pixels, int width, int x, int y)
{
    return pixels + ((size_t)y * width + x) * 4;
}

static int apart(const Uint8 *a, const Uint8 *b)
{
    return abs(a[0] - b[0]) + abs(a[1] - b[1]) + abs(a[2] - b[2]);
}

static bool repeats(const Uint8 *pixels, int width, int height, bool across)
{
    int length = across ? height : width, last = (across ? width : height) - 1;
    float seam = 1.0f, inside = 1.0f;
    for (int i = 0; i < length; i++) {
        const Uint8 *start = across ? at(pixels, width, 0, i) : at(pixels, width, i, 0);
        const Uint8 *next = across ? at(pixels, width, 1, i) : at(pixels, width, i, 1);
        const Uint8 *end = across ? at(pixels, width, last, i) : at(pixels, width, i, last);
        seam += (float)apart(start, end);
        inside += (float)apart(start, next);
    }
    return seam <= inside * SEAM;
}

static int fold(int value, int size, bool around)
{
    return around ? (value % size + size) % size : SDL_clamp(value, 0, size - 1);
}

static void spread_colors(Uint8 *pixels, int width, int height)
{
    size_t count = (size_t)width * height;
    Uint8 *known = malloc(count), *next = malloc(count);
    for (size_t i = 0; known && next && i < count; i++)
        known[i] = pixels[i * 4 + 3] >= SEEN;
    for (int step = 0; known && next && step < SPREAD; step++) {
        memcpy(next, known, count);
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++) {
                size_t place = (size_t)y * width + x;
                int sum[3] = {0}, found = 0;
                for (int i = 0; i < 9 && !known[place]; i++) {
                    int beside = fold(x + i % 3 - 1, width, false), below = fold(y + i / 3 - 1, height, false);
                    size_t other = (size_t)below * width + beside;
                    for (int c = 0; c < 3 && known[other]; c++)
                        sum[c] += pixels[other * 4 + c];
                    found += known[other];
                }
                for (int c = 0; c < 3 && found; c++)
                    pixels[place * 4 + c] = (Uint8)(sum[c] / found);
                next[place] = known[place] || found;
            }
        Uint8 *swap = known;
        known = next;
        next = swap;
    }
    free(known);
    free(next);
}

SDL_Surface *enlarge_prepare(const Uint8 *pixels, int width, int height, bool see_through)
{
    size_t size = (size_t)width * height * 4;
    Uint8 *copy = malloc(size);
    SDL_Surface *picture = SDL_CreateSurface(width + BORDER * 2, height + BORDER * 2, SDL_PIXELFORMAT_RGB24);
    if (copy && picture) {
        bool across = repeats(pixels, width, height, true), down = repeats(pixels, width, height, false);
        memcpy(copy, pixels, size);
        if (see_through)
            spread_colors(copy, width, height);
        for (int y = 0; y < picture->h; y++) {
            Uint8 *row = (Uint8 *)picture->pixels + (size_t)y * picture->pitch;
            for (int x = 0; x < picture->w; x++)
                memcpy(row + x * 3, at(copy, width, fold(x - BORDER, width, across), fold(y - BORDER, height, down)), 3);
        }
    }
    free(copy);
    return picture;
}

static float curve(const float v[4], float t)
{
    return v[1] + 0.5f * t * (v[2] - v[0] + t * (2.0f * v[0] - 5.0f * v[1] + 4.0f * v[2] - v[3] + t * (3.0f * (v[1] - v[2]) + v[3] - v[0])));
}

static float alpha_at(const Uint8 *pixels, int width, int height, float x, float y)
{
    int left = (int)SDL_floorf(x), top = (int)SDL_floorf(y);
    float rows[4];
    for (int j = 0; j < 4; j++) {
        float row[4];
        for (int i = 0; i < 4; i++)
            row[i] = at(pixels, width, fold(left + i - 1, width, false), fold(top + j - 1, height, false))[3];
        rows[j] = curve(row, x - (float)left);
    }
    return curve(rows, y - (float)top);
}

static bool only_holes(const Uint8 *pixels, int count)
{
    int between = 0;
    for (int i = 0; i < count; i++)
        between += pixels[i * 4 + 3] >= SEEN && pixels[i * 4 + 3] <= 255 - SEEN;
    return between * 50 < count;
}

static void halve(Uint8 *pixels, int *width, int *height)
{
    int across = *width / 2, down = *height / 2;
    for (int y = 0; y < down; y++)
        for (int x = 0; x < across; x++)
            for (int c = 0; c < 4; c++) {
                size_t from = ((size_t)y * 2 * *width + (size_t)x * 2) * 4 + c, row = (size_t)*width * 4;
                pixels[((size_t)y * across + x) * 4 + c] = (Uint8)((pixels[from] + pixels[from + 4] + pixels[from + row] + pixels[from + row + 4] + 2) / 4);
            }
    *width = across;
    *height = down;
}

Uint8 *enlarge_finish(const SDL_Surface *large, const Uint8 *pixels, int width, int height, bool see_through, int *new_width, int *new_height)
{
    int across = width * ENLARGED, down = height * ENLARGED, skip = BORDER * ENLARGED;
    SDL_Surface *plain = large->w == across + skip * 2 && large->h == down + skip * 2 ? SDL_ConvertSurface((SDL_Surface *)large, SDL_PIXELFORMAT_RGB24) : NULL;
    Uint8 *result = plain ? malloc((size_t)across * down * 4) : NULL;
    bool holes = see_through && only_holes(pixels, width * height);
    for (int y = 0; result && y < down; y++)
        for (int x = 0; x < across; x++) {
            Uint8 *to = result + ((size_t)y * across + x) * 4;
            memcpy(to, (const Uint8 *)plain->pixels + (size_t)(y + skip) * plain->pitch + (size_t)(x + skip) * 3, 3);
            float alpha = see_through ? alpha_at(pixels, width, height, ((float)x + 0.5f) / ENLARGED - 0.5f, ((float)y + 0.5f) / ENLARGED - 0.5f) : 255.0f;
            to[3] = (Uint8)SDL_clamp(holes ? (alpha - 128.0f) * 4.0f + 128.0f : alpha, 0.0f, 255.0f);
        }
    SDL_DestroySurface(plain);
    *new_width = across;
    *new_height = down;
    while (result && SDL_max(*new_width, *new_height) > LARGEST && SDL_min(*new_width, *new_height) > 1)
        halve(result, new_width, new_height);
    return result;
}
