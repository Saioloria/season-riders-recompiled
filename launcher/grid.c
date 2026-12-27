#include "grid.h"

#include <math.h>
#include <string.h>

#define WIDEST 40

static void blur_line(const float *from, float *to, int count, int step, const float *weights, int reach)
{
    for (int i = 0; i < count; i++) {
        float sum = 0.0f;
        for (int k = -reach; k <= reach; k++)
            sum += from[SDL_clamp(i + k, 0, count - 1) * step] * weights[k < 0 ? -k : k];
        to[i * step] = sum;
    }
}

void grid_blur(float *values, int width, int height, float sigma)
{
    float weights[WIDEST + 1], total = 0.0f;
    int reach = SDL_min((int)ceilf(sigma * 3.0f), WIDEST);
    float *half = SDL_malloc((size_t)width * height * sizeof *half);
    if (!half)
        return;
    for (int i = 0; i <= reach; i++) {
        weights[i] = expf(-(float)(i * i) / (2.0f * sigma * sigma));
        total += i ? weights[i] * 2.0f : weights[i];
    }
    for (int i = 0; i <= reach; i++)
        weights[i] /= total;
    for (int y = 0; y < height; y++)
        blur_line(values + (size_t)y * width, half + (size_t)y * width, width, 1, weights, reach);
    for (int x = 0; x < width; x++)
        blur_line(half + x, values + x, height, width, weights, reach);
    SDL_free(half);
}

void grid_drop_small(bool *cells, int width, int height, int least)
{
    static const int ways[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    int count = width * height;
    bool *seen = SDL_calloc((size_t)count, sizeof *seen);
    int *found = SDL_malloc((size_t)count * sizeof *found);
    for (int start = 0; seen && found && start < count; start++) {
        int size = 0;
        if (!cells[start] || seen[start])
            continue;
        found[size++] = start;
        seen[start] = true;
        for (int i = 0; i < size; i++) {
            for (int way = 0; way < 4; way++) {
                int x = found[i] % width + ways[way][0], y = found[i] / width + ways[way][1], next = y * width + x;
                if (x < 0 || y < 0 || x >= width || y >= height || !cells[next] || seen[next])
                    continue;
                seen[next] = true;
                found[size++] = next;
            }
        }
        for (int i = 0; i < size && size < least; i++)
            cells[found[i]] = false;
    }
    SDL_free(seen);
    SDL_free(found);
}

float grid_step(float value, float middle, float steepness)
{
    return SDL_clamp((value - middle) * steepness + 0.5f, 0.0f, 1.0f);
}

Uint8 *grid_pixel(const SDL_Surface *surface, int x, int y)
{
    return (Uint8 *)surface->pixels + (size_t)y * surface->pitch + (size_t)x * 4;
}
