#include "looks_inner.h"

#include <math.h>
#include <stdlib.h>

#include "log.h"

#pragma code_seg(".r9$m")

#define WIDE 256
#define STEPS 9

typedef enum { DETAIL_SAND, DETAIL_EARTH, DETAIL_ROCK, DETAIL_PAVING, DETAIL_BARK, DETAIL_WOOD, DETAIL_WATER, DETAILS } detail_t;

static float chance(int x, int y, int seed)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)seed * 2246822519u;
    h = (h ^ h >> 13) * 1274126177u;
    return (float)((h ^ h >> 16) & 0xFFFFFF) / 16777215.0f;
}

static int around(int value, int size)
{
    return (value % size + size) % size;
}

static float noise(float x, float y, int wide, int high, int seed)
{
    x *= (float)wide;
    y *= (float)high;
    int column = (int)floorf(x), row = (int)floorf(y);
    float right = x - (float)column, down = y - (float)row;
    right = right * right * (3.0f - 2.0f * right);
    down = down * down * (3.0f - 2.0f * down);
    int left = around(column, wide), next = around(column + 1, wide), top = around(row, high), low = around(row + 1, high);
    float above = chance(left, top, seed) * (1.0f - right) + chance(next, top, seed) * right, below = chance(left, low, seed) * (1.0f - right) + chance(next, low, seed) * right;
    return above * (1.0f - down) + below * down;
}

static float layers(float x, float y, int wide, int high, int count, int seed)
{
    float sum = 0.0f, part = 0.5f;
    for (int i = 0; i < count; i++, part *= 0.5f)
        sum += (noise(x, y, wide << i, high << i, seed + i) - 0.5f) * part;
    return sum;
}

static void nearest(float x, float y, int cells, int seed, float *first, float *second)
{
    x *= (float)cells;
    y *= (float)cells;
    int column = (int)floorf(x), row = (int)floorf(y);
    *first = *second = 9.0f;
    for (int j = -1; j <= 1; j++)
        for (int i = -1; i <= 1; i++) {
            int a = around(column + i, cells), b = around(row + j, cells);
            float across = (float)(column + i) + chance(a, b, seed) - x, along = (float)(row + j) + chance(a, b, seed + 1) - y, away = sqrtf(across * across + along * along);
            if (away < *first) {
                *second = *first;
                *first = away;
            } else if (away < *second) {
                *second = away;
            }
        }
}

static float height_of(detail_t detail, float x, float y)
{
    float first, second;
    switch (detail) {
    case DETAIL_SAND:
        return 0.35f * sinf(6.2831853f * (y * 7.0f + 1.6f * layers(x, y, 3, 3, 3, 11))) * (0.6f + layers(x, y, 2, 2, 2, 17)) + 1.1f * layers(x, y, 64, 64, 2, 23) + 0.6f * layers(x, y, 5, 5, 3, 29);
    case DETAIL_EARTH:
        nearest(x, y, 30, 31, &first, &second);
        return 0.9f * layers(x, y, 18, 18, 4, 37) + 1.1f * SDL_max(0.0f, 0.4f - first) + 0.25f * layers(x, y, 7, 7, 2, 43);
    case DETAIL_ROCK:
        nearest(x + 0.05f * layers(x, y, 8, 8, 3, 47), y + 0.05f * layers(x, y, 8, 8, 3, 53), 7, 59, &first, &second);
        return 1.4f * layers(x, y, 9, 9, 5, 61) - 0.5f * SDL_max(0.0f, 0.09f - (second - first)) / 0.09f + 0.35f * fabsf(layers(x, y, 9, 9, 4, 67));
    case DETAIL_PAVING:
        return 0.8f * layers(x, y, 30, 30, 3, 71) + 0.25f * layers(x, y, 9, 9, 2, 73);
    case DETAIL_BARK: {
        float bent = x + 0.05f * layers(x, y, 4, 3, 3, 79);
        return 1.2f * (0.5f - fabsf(noise(bent, y, 18, 4, 83) - 0.5f) * 2.0f) + 0.9f * layers(bent, y, 36, 6, 3, 89) + 0.4f * layers(x, y, 32, 32, 2, 97);
    }
    case DETAIL_WATER:
        return layers(x + 0.04f * layers(x, y, 3, 3, 2, 113), y, 7, 7, 3, 127) - 0.5f * fabsf(layers(x, y, 9, 9, 2, 131));
    default: {
        float bent = x + 0.02f * layers(x, y, 3, 2, 3, 101);
        return 1.0f * layers(bent, y, 40, 2, 3, 103) + 0.8f * layers(bent, y, 14, 1, 2, 107) - 0.8f * SDL_max(0.0f, noise(bent, y, 64, 5, 109) - 0.8f);
    }
    }
}

static void make_pattern(detail_t detail, uint8_t *pixels, float *heights)
{
    const int count = WIDE * WIDE;
    float sum = 0.0f, spread = 0.0f;
    for (int i = 0; i < count; i++)
        sum += heights[i] = height_of(detail, ((float)(i % WIDE) + 0.5f) / WIDE, ((float)(i / WIDE) + 0.5f) / WIDE);
    sum /= (float)count;
    for (int i = 0; i < count; i++)
        spread += (heights[i] - sum) * (heights[i] - sum);
    spread = sqrtf(spread / (float)count);
    for (int i = 0; i < count; i++)
        heights[i] = (heights[i] - sum) / (spread * 6.0f);
    for (int i = 0; i < count; i++) {
        int x = i % WIDE, y = i / WIDE;
        float across = heights[y * WIDE + around(x + 1, WIDE)] - heights[y * WIDE + around(x - 1, WIDE)], along = heights[around(y + 1, WIDE) * WIDE + x] - heights[around(y - 1, WIDE) * WIDE + x];
        const float all[3] = {across * 1.6f, along * 1.6f, heights[i]};
        for (int k = 0; k < 3; k++)
            pixels[i * 4 + k] = (uint8_t)(SDL_clamp(0.5f + all[k], 0.0f, 1.0f) * 255.0f + 0.5f);
        pixels[i * 4 + 3] = 255;
    }
}

static uint32_t smaller(const uint8_t *from, uint8_t *to, int wide)
{
    for (int y = 0; y < wide / 2; y++)
        for (int x = 0; x < wide / 2; x++)
            for (int k = 0; k < 4; k++) {
                const uint8_t *at = from + (y * 2 * wide + x * 2) * 4 + k;
                *to++ = (uint8_t)((at[0] + at[4] + at[wide * 4] + at[wide * 4 + 4] + 2) / 4);
            }
    return (uint32_t)(wide / 2 * (wide / 2) * 4);
}

SDL_GPUTexture *detail_patterns(SDL_GPUDevice *gpu)
{
    SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(gpu);
    Uint32 one = 0;
    for (int i = 0; i < STEPS; i++)
        one += (Uint32)(WIDE >> i) * (WIDE >> i) * 4;
    SDL_GPUTexture *made = SDL_CreateGPUTexture(gpu, &(SDL_GPUTextureCreateInfo){.type = SDL_GPU_TEXTURETYPE_2D_ARRAY, .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, .usage = SDL_GPU_TEXTUREUSAGE_SAMPLER, .width = WIDE, .height = WIDE,
                                                .layer_count_or_depth = DETAILS, .num_levels = STEPS});
    SDL_GPUTransferBuffer *buffer = SDL_CreateGPUTransferBuffer(gpu, &(SDL_GPUTransferBufferCreateInfo){.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = one * DETAILS});
    float *heights = malloc(WIDE * WIDE * sizeof(float));
    uint8_t *bytes = buffer ? SDL_MapGPUTransferBuffer(gpu, buffer, false) : NULL, *kept = malloc(one);
    if (!commands || !made || !bytes || !heights || !kept) {
        log_line("looks: no patterns: %s", SDL_GetError());
        free(heights);
        free(kept);
        return NULL;
    }
    Uint64 started = SDL_GetTicks();
    for (int i = 0; i < DETAILS; i++) {
        Uint32 at = WIDE * WIDE * 4, from = 0;
        make_pattern((detail_t)i, kept, heights);
        for (int wide = WIDE; wide > 1; wide /= 2) {
            Uint32 next = at;
            at += smaller(kept + from, kept + at, wide);
            from = next;
        }
        memcpy(bytes + one * (Uint32)i, kept, one);
    }
    free(heights);
    free(kept);
    SDL_UnmapGPUTransferBuffer(gpu, buffer);
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(commands);
    for (Uint32 i = 0; i < DETAILS; i++) {
        Uint32 at = one * i;
        for (Uint32 level = 0; level < STEPS; level++) {
            Uint32 wide = WIDE >> level;
            SDL_UploadToGPUTexture(copy, &(SDL_GPUTextureTransferInfo){.transfer_buffer = buffer, .offset = at}, &(SDL_GPUTextureRegion){.texture = made, .mip_level = level, .layer = i, .w = wide, .h = wide, .d = 1}, false);
            at += wide * wide * 4;
        }
    }
    SDL_EndGPUCopyPass(copy);
    SDL_SubmitGPUCommandBuffer(commands);
    SDL_ReleaseGPUTransferBuffer(gpu, buffer);
    log_line("looks: %d patterns in %u ms", (int)DETAILS, (unsigned)(SDL_GetTicks() - started));
    return made;
}
