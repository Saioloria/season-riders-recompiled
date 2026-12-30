#include "effects_inner.h"

#include <math.h>
#include <string.h>

#include "effect_shaders.h"
#include "log.h"

#pragma code_seg(".r9$m")

#define TILE 4.0f
#define WAYS 8

typedef struct {
    D3DMATRIX to_clip, sun_space[SUN_PARTS];
    float map_place[4], eye[4], tile[4], look[4], fog[4], fog_color[4], to_sun[4], shadow[4], reach[4], track_place[4], mist[4];
} snow_block_t;

typedef struct {
    SDL_GPUGraphicsPipeline *pipeline;
    SDL_GPUTextureFormat format, depth;
    SDL_GPUSampleCount samples;
} way_t;

static const struct {
    float reach, thickness, sparks;
    int across;
} kinds_of_snow[STRENGTHS] = {[STRENGTH_LIGHT] = {18.0f, 0.06f, 0.80f, 24}, [STRENGTH_MEDIUM] = {24.0f, 0.12f, 0.65f, 32}, [STRENGTH_HIGH] = {30.0f, 0.20f, 0.5f, 40}, [STRENGTH_ULTRA] = {36.0f, 0.27f, 0.25f, 48}};

static SDL_GPUDevice *gpu;
static SDL_GPUShader *vertex, *pixel;
static SDL_GPUSampler *soft, *repeated;
static way_t ways[WAYS];
static int way_count;

bool snowfield_start(SDL_GPUDevice *device)
{
    gpu = device;
    vertex = SHADER(device, snow_vert, true, 4, 1);
    pixel = SHADER(device, snow_frag, false, 5, 1);
    soft = SDL_CreateGPUSampler(gpu, &(SDL_GPUSamplerCreateInfo){.min_filter = SDL_GPU_FILTER_LINEAR, .mag_filter = SDL_GPU_FILTER_LINEAR, .address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
                                 .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE});
    repeated = SDL_CreateGPUSampler(gpu, &(SDL_GPUSamplerCreateInfo){.min_filter = SDL_GPU_FILTER_LINEAR, .mag_filter = SDL_GPU_FILTER_LINEAR});
    return vertex && pixel && soft && repeated;
}

float snowfield_reach(strength_t strength)
{
    return kinds_of_snow[strength].reach;
}

static SDL_GPUGraphicsPipeline *way_for(const surroundings_t *around)
{
    for (int i = 0; i < way_count; i++)
        if (ways[i].format == around->format && ways[i].depth == around->depth && ways[i].samples == around->samples)
            return ways[i].pipeline;
    if (way_count == WAYS)
        return NULL;
    way_t *made = &ways[way_count++];
    *made = (way_t){SDL_CreateGPUGraphicsPipeline(gpu, &(SDL_GPUGraphicsPipelineCreateInfo){.vertex_shader = vertex, .fragment_shader = pixel, .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP,
        .rasterizer_state = {.enable_depth_clip = true}, .multisample_state = {.sample_count = around->samples},
        .depth_stencil_state = {.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL, .enable_depth_test = true, .enable_depth_write = true},
        .target_info = {.color_target_descriptions = &(SDL_GPUColorTargetDescription){.format = around->format, .blend_state = {SDL_GPU_BLENDFACTOR_SRC_ALPHA, SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_GPU_BLENDOP_ADD,
            SDL_GPU_BLENDFACTOR_ZERO, SDL_GPU_BLENDFACTOR_ONE, SDL_GPU_BLENDOP_ADD, .enable_blend = true}}, .num_color_targets = 1, .depth_stencil_format = around->depth, .has_depth_stencil_target = true}}),
        around->format, around->depth, around->samples};
    if (!made->pipeline)
        log_line("effects: no pipeline for snow: %s", SDL_GetError());
    return made->pipeline;
}

void snowfield_make_ready(const surroundings_t *around)
{
    way_for(around);
}

static bool is_seen(float x, float z)
{
    const D3DMATRIX *view = &effects_scene.view;
    const float wide = effects_scene.projection.m[0][0], radius = TILE * 0.9f, place[3] = {x + TILE / 2.0f, effects_scene.eye[1], z + TILE / 2.0f};
    float at[3];
    for (int i = 0; i < 3; i++)
        at[i] = place[0] * view->m[0][i] + place[1] * view->m[1][i] + place[2] * view->m[2][i] + view->m[3][i];
    if (at[0] * at[0] + at[1] * at[1] + at[2] * at[2] < 100.0f)
        return true;
    return at[2] > -radius && fabsf(at[0]) * wide - radius * sqrtf(1.0f + wide * wide) < at[2] + 4.0f;
}

void snowfield_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, strength_t strength, const surroundings_t *around, const sun_t *sun, SDL_GPUTexture *sun_map, SDL_GPUSampler *compared, SDL_GPUTexture *tracks, const float *track_place)
{
    const ground_map_t *map = &effects_ground;
    const float *eye = effects_scene.eye, reach = kinds_of_snow[strength].reach;
    const int across = kinds_of_snow[strength].across;
    SDL_GPUGraphicsPipeline *pipeline = way_for(around);
    if (!pipeline)
        return;
    snow_block_t block = {.to_clip = effects_scene.to_clip, .map_place = {map->middle[0], map->middle[1], 0.5f / map->reach, 2.0f * GROUND_DEEP}, .look = {reach, kinds_of_snow[strength].thickness, map->height, 1.0f - (1.0f - kinds_of_snow[strength].sparks) * 0.12f},
                          .tile = {0, 0, TILE, (float)across}};
    memcpy(block.eye, eye, sizeof effects_scene.eye);
    memcpy(block.fog, around->fog, sizeof block.fog);
    memcpy(block.fog_color, around->fog_color, 3 * sizeof(float));
    memcpy(block.to_sun, effects_scene.to_sun, sizeof effects_scene.to_sun);
    memcpy(block.track_place, track_place, sizeof block.track_place);
    memcpy(block.mist, effects_scene.mist, sizeof block.mist);
    if (sun) {
        memcpy(block.sun_space, sun->space, sizeof block.sun_space);
        block.to_sun[3] = effects_scene.clear;
        block.shadow[0] = (float)sun->parts;
        block.shadow[1] = 1.0f / (float)sun->size;
        block.shadow[2] = 1.6f;
    }
    const SDL_GPUTextureSamplerBinding pictures[] = {{map->color, soft}, {map->surface, soft}, {map->depth, soft}, {tracks, repeated}, {sun_map, compared}};
    SDL_BindGPUGraphicsPipeline(pass, pipeline);
    SDL_BindGPUVertexSamplers(pass, 0, pictures, 4);
    SDL_BindGPUFragmentSamplers(pass, 0, pictures, 5);
    SDL_PushGPUFragmentUniformData(commands, 0, &block, sizeof block);
    int from_x = (int)floorf((eye[0] - reach) / TILE), to_x = (int)floorf((eye[0] + reach) / TILE), from_z = (int)floorf((eye[2] - reach) / TILE), to_z = (int)floorf((eye[2] + reach) / TILE);
    for (int j = from_z; j <= to_z; j++)
        for (int i = from_x; i <= to_x; i++) {
            float x = (float)i * TILE, z = (float)j * TILE;
            if (!is_seen(x, z))
                continue;
            block.tile[0] = x;
            block.tile[1] = z;
            SDL_PushGPUVertexUniformData(commands, 0, &block, sizeof block);
            SDL_DrawGPUPrimitives(pass, 4, (Uint32)(across * across), 0, 0);
        }
}
