#ifndef SR_RENDER9_WAYS_H
#define SR_RENDER9_WAYS_H

#include "effects.h"
#include "render9_inner.h"

typedef enum { VARIANT_PLAIN, VARIANT_WORLD, VARIANT_GROUND, VARIANT_ABOVE, VARIANT_WATER, VARIANTS } variant_t;

bool ways_start(SDL_GPUShader *vertex, SDL_GPUShader *pixel, const effect_shaders_t *effects, SDL_GPUTextureFormat depth);
SDL_GPUGraphicsPipeline *ways_find(const state_t *state, D3DPRIMITIVETYPE type, UINT stride, const picture_t *color, bool depth, variant_t variant);
SDL_GPUSampleCount ways_samples(UINT samples);
void ways_prepare(const picture_t *shown);
int ways_ready(int *all);
bool ways_write(const char *path);

#endif
