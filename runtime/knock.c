#include "knock.h"

#include <math.h>

#define TURN 6.2831853f
#define LOUDEST 18400.0f
#define SECOND 0.17f
#define STARTS 0.001f

static float noise(void)
{
    static uint32_t state = 1;
    state = state * 1664525u + 1013904223u;
    return (float)(state >> 16) / 32767.5f - 1.0f;
}

static float hoof(float time, float pitch)
{
    if (time < 0.0f)
        return 0.0f;
    float body = 0.6f * sinf(TURN * 520.0f * pitch * time) + 0.35f * sinf(TURN * 1130.0f * pitch * time);
    float thump = 0.5f * sinf(TURN * 140.0f * pitch * time);
    float sound = body * expf(-time / 0.018f) + thump * expf(-time / 0.035f) + 0.25f * noise() * expf(-time / 0.006f);
    return sound * fminf(time / STARTS, 1.0f);
}

void knock_fill(int16_t samples[KNOCK_SAMPLES])
{
    static float sound[KNOCK_SAMPLES];
    float highest = 0.0f;
    for (int i = 0; i < KNOCK_SAMPLES; i++) {
        float time = (float)i / KNOCK_RATE;
        sound[i] = hoof(time, 1.0f) + 0.9f * hoof(time - SECOND, 1.12f);
        highest = fmaxf(highest, fabsf(sound[i]));
    }
    for (int i = 0; i < KNOCK_SAMPLES; i++)
        samples[i] = (int16_t)lroundf(sound[i] / highest * LOUDEST);
}
