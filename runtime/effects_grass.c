#include "effects_inner.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "effect_shaders.h"
#include "log.h"
#include "options.h"

#pragma code_seg(".r9$m")

#define TILE 4.0f
#define WAYS 8
#define PICTURE_WIDE 1024
#define PICTURE_HIGH 256
#define PICTURE_LEVELS 8
#define PICTURE_TUFTS 4

typedef struct {
    D3DMATRIX to_clip, sun_space[SUN_PARTS];
    float map_place[4], eye[4], tile[4], look[4], season[4], fog[4], to_sun[4], shadow[4], breeze[4], track_place[4], mist[4];
} grass_block_t;

typedef struct {
    SDL_GPUGraphicsPipeline *blades, *tufts;
    SDL_GPUTextureFormat format, depth;
    SDL_GPUSampleCount samples;
} way_t;

static const struct {
    float reach, blades, tufts, height;
} ways_to_grow[GRASSES] = {[GRASS_AS_BEFORE] = {38.0f, 0.0f, 0.9f, 1.25f}, [GRASS_LIGHT] = {26.0f, 0.0f, 1.6f, 0.8f}, [GRASS_MEDIUM] = {32.0f, 0.0f, 3.2f, 0.85f}, [GRASS_HIGH] = {36.0f, 90.0f, 2.2f, 0.9f},
                           [GRASS_ULTRA] = {42.0f, 260.0f, 0.8f, 0.9f}};

static SDL_GPUDevice *gpu;
static SDL_GPUShader *blade_vertex, *blade_pixel, *tuft_vertex, *tuft_pixel;
static SDL_GPUTexture *picture;
static SDL_GPUSampler *plain, *sharp, *repeated;
static way_t ways[WAYS];
static int way_count;

static uint32_t next_chance(uint32_t *seed)
{
    *seed = *seed * 1664525u + 1013904223u;
    return *seed >> 8;
}

static float between(uint32_t *seed, float low, float high)
{
    return low + (high - low) * (float)(next_chance(seed) & 0xFFFF) / 65535.0f;
}

static void draw_blade(uint8_t *pixels, int left, int wide, float root, float tip, float height, float thick, float bright)
{
    for (int y = 0; y < (int)(height * PICTURE_HIGH); y++) {
        float level = (float)y / (height * PICTURE_HIGH), at = root + (tip - root) * level * level, half = thick * (1.0f - powf(level, 1.7f)) + 0.4f;
        for (int x = (int)(at - half); x <= (int)(at + half + 1.0f); x++) {
            if (x < 1 || x >= wide - 1 || fabsf((float)x - at) > half)
                continue;
            uint8_t *pixel = pixels + (((PICTURE_HIGH - 1 - y) * PICTURE_WIDE) + left + x) * 4;
            float rib = fabsf((float)x - at) < half * 0.25f ? 1.12f : 1.0f, shade = bright * (0.45f + 0.55f * level) * rib;
            pixel[0] = pixel[1] = pixel[2] = (uint8_t)SDL_clamp(shade * 255.0f, 0.0f, 255.0f);
            pixel[3] = 255;
        }
    }
}

static uint8_t *paint_tufts(void)
{
    uint8_t *pixels = malloc(PICTURE_WIDE * PICTURE_HIGH * 4 * 2);
    uint32_t seed = 20261230;
    if (!pixels)
        return NULL;
    for (int i = 0; i < PICTURE_WIDE * PICTURE_HIGH; i++)
        memcpy(pixels + i * 4, (uint8_t[4]){110, 110, 110, 0}, 4);
    for (int tuft = 0; tuft < PICTURE_TUFTS; tuft++) {
        int wide = PICTURE_WIDE / PICTURE_TUFTS, blades = 17;
        for (int i = 0; i < blades; i++) {
            float part = ((float)i + between(&seed, -0.3f, 0.3f)) / (float)(blades - 1), side = part * 2.0f - 1.0f, root = (0.5f + side * 0.23f) * (float)wide;
            float height = between(&seed, 0.55f, 0.98f) * (1.0f - 0.42f * side * side), tip = root + (side * 0.34f + between(&seed, -0.09f, 0.09f)) * (float)wide;
            draw_blade(pixels, tuft * wide, wide, root, SDL_clamp(tip, 4.0f, (float)wide - 4.0f), height, between(&seed, 3.0f, 5.5f), between(&seed, 0.62f, 1.0f));
        }
    }
    return pixels;
}

static int shrink(const uint8_t *from, uint8_t *to, int wide, int high)
{
    for (int y = 0; y < high / 2; y++)
        for (int x = 0; x < wide / 2; x++) {
            int sum[4] = {0};
            for (int i = 0; i < 4; i++) {
                const uint8_t *pixel = from + ((y * 2 + (i >> 1)) * wide + x * 2 + (i & 1)) * 4;
                for (int k = 0; k < 3; k++)
                    sum[k] += pixel[k] * (pixel[3] + 1);
                sum[3] += pixel[3];
            }
            for (int k = 0; k < 3; k++)
                to[(y * (wide / 2) + x) * 4 + k] = (uint8_t)(sum[k] / (sum[3] + 4));
            to[(y * (wide / 2) + x) * 4 + 3] = (uint8_t)SDL_min(sum[3] * 28 / 100, 255);
        }
    return wide / 2 * (high / 2) * 4;
}

static bool load_picture(void)
{
    uint8_t *pixels = paint_tufts();
    Uint32 all = PICTURE_WIDE * PICTURE_HIGH * 4 * 2;
    picture = SDL_CreateGPUTexture(gpu, &(SDL_GPUTextureCreateInfo){.type = SDL_GPU_TEXTURETYPE_2D, .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, .width = PICTURE_WIDE, .height = PICTURE_HIGH, .layer_count_or_depth = 1,
                                   .num_levels = PICTURE_LEVELS, .usage = SDL_GPU_TEXTUREUSAGE_SAMPLER});
    SDL_GPUTransferBuffer *buffer = SDL_CreateGPUTransferBuffer(gpu, &(SDL_GPUTransferBufferCreateInfo){.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = all});
    uint8_t *mapped = buffer ? SDL_MapGPUTransferBuffer(gpu, buffer, false) : NULL;
    SDL_GPUCommandBuffer *commands = mapped && pixels && picture ? SDL_AcquireGPUCommandBuffer(gpu) : NULL;
    if (!commands) {
        free(pixels);
        return false;
    }
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(commands);
    int at = 0, wide = PICTURE_WIDE, high = PICTURE_HIGH;
    int starts[PICTURE_LEVELS];
    for (int level = 0; level < PICTURE_LEVELS; level++, wide /= 2, high /= 2) {
        starts[level] = at;
        at += wide * high * 4;
        if (level + 1 < PICTURE_LEVELS)
            shrink(pixels + starts[level], pixels + at, wide, high);
    }
    memcpy(mapped, pixels, (size_t)at);
    SDL_UnmapGPUTransferBuffer(gpu, buffer);
    for (int level = 0; level < PICTURE_LEVELS; level++)
        SDL_UploadToGPUTexture(copy, &(SDL_GPUTextureTransferInfo){.transfer_buffer = buffer, .offset = (Uint32)starts[level]},
                               &(SDL_GPUTextureRegion){.texture = picture, .mip_level = (Uint32)level, .w = PICTURE_WIDE >> level, .h = PICTURE_HIGH >> level, .d = 1}, false);
    SDL_EndGPUCopyPass(copy);
    SDL_SubmitGPUCommandBuffer(commands);
    SDL_ReleaseGPUTransferBuffer(gpu, buffer);
    free(pixels);
    return true;
}

bool grass_start(SDL_GPUDevice *device)
{
    gpu = device;
    blade_vertex = SHADER(device, blade_vert, true, 5, 1);
    blade_pixel = SHADER(device, blade_frag, false, 0, 1);
    tuft_vertex = SHADER(device, tuft_vert, true, 5, 1);
    tuft_pixel = SHADER(device, tuft_frag, false, 1, 1);
    plain = SDL_CreateGPUSampler(gpu, &(SDL_GPUSamplerCreateInfo){.min_filter = SDL_GPU_FILTER_LINEAR, .mag_filter = SDL_GPU_FILTER_LINEAR, .address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
                                  .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE});
    sharp = SDL_CreateGPUSampler(gpu, &(SDL_GPUSamplerCreateInfo){.min_filter = SDL_GPU_FILTER_LINEAR, .mag_filter = SDL_GPU_FILTER_LINEAR, .mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR, .max_lod = 5.0f,
                                  .address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE, .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE});
    repeated = SDL_CreateGPUSampler(gpu, &(SDL_GPUSamplerCreateInfo){.min_filter = SDL_GPU_FILTER_LINEAR, .mag_filter = SDL_GPU_FILTER_LINEAR});
    return repeated && blade_vertex && blade_pixel && tuft_vertex && tuft_pixel && plain && sharp && load_picture();
}

float grass_reach(grass_t strength)
{
    return ways_to_grow[strength].reach;
}

static SDL_GPUGraphicsPipeline *make_way(const surroundings_t *around, bool tufts)
{
    return SDL_CreateGPUGraphicsPipeline(gpu, &(SDL_GPUGraphicsPipelineCreateInfo){.vertex_shader = tufts ? tuft_vertex : blade_vertex, .fragment_shader = tufts ? tuft_pixel : blade_pixel,
        .primitive_type = tufts ? SDL_GPU_PRIMITIVETYPE_TRIANGLELIST : SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP, .rasterizer_state = {.enable_depth_clip = true},
        .multisample_state = {.sample_count = around->samples, .enable_alpha_to_coverage = tufts && around->samples > SDL_GPU_SAMPLECOUNT_1},
        .depth_stencil_state = {.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL, .enable_depth_test = true, .enable_depth_write = true},
        .target_info = {.color_target_descriptions = &(SDL_GPUColorTargetDescription){.format = around->format}, .num_color_targets = 1, .depth_stencil_format = around->depth, .has_depth_stencil_target = true}});
}

static const way_t *way_for(const surroundings_t *around)
{
    for (int i = 0; i < way_count; i++)
        if (ways[i].format == around->format && ways[i].depth == around->depth && ways[i].samples == around->samples)
            return ways[i].blades && ways[i].tufts ? &ways[i] : NULL;
    if (way_count == WAYS)
        return NULL;
    way_t *made = &ways[way_count++];
    *made = (way_t){make_way(around, false), make_way(around, true), around->format, around->depth, around->samples};
    if (!made->blades || !made->tufts)
        log_line("effects: no pipeline for grass: %s", SDL_GetError());
    return made->blades && made->tufts ? made : NULL;
}

void grass_make_ready(const surroundings_t *around)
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

static void draw_tiles(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, grass_block_t *block, float reach, float each_meter, bool tufts)
{
    const float *eye = effects_scene.eye;
    int from_x = (int)floorf((eye[0] - reach) / TILE), to_x = (int)floorf((eye[0] + reach) / TILE), from_z = (int)floorf((eye[2] - reach) / TILE), to_z = (int)floorf((eye[2] + reach) / TILE);
    const float all = each_meter * TILE * TILE;
    block->tile[2] = TILE;
    block->tile[3] = all;
    for (int j = from_z; j <= to_z; j++)
        for (int i = from_x; i <= to_x; i++) {
            float x = (float)i * TILE, z = (float)j * TILE, side = SDL_max(fabsf(x + TILE / 2.0f - eye[0]) - TILE / 2.0f, 0.0f), along = SDL_max(fabsf(z + TILE / 2.0f - eye[2]) - TILE / 2.0f, 0.0f);
            float away = sqrtf(side * side + along * along);
            if (away >= reach || !is_seen(x, z))
                continue;
            float keep = tufts ? SDL_min(1.6f * (1.0f - away / reach), 1.0f) : powf(1.0f - away / reach, 1.3f);
            Uint32 corners = tufts ? 18 : away < 8.0f ? 7 : away < 16.0f ? 5 : 3, count = (Uint32)ceilf(all * keep);
            block->tile[0] = x;
            block->tile[1] = z;
            block->season[3] = (float)corners;
            SDL_PushGPUVertexUniformData(commands, 0, block, sizeof *block);
            SDL_DrawGPUPrimitives(pass, corners, count, 0, 0);
        }
}

void grass_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, grass_t strength, const surroundings_t *around, const sun_t *sun, SDL_GPUTexture *sun_map, SDL_GPUSampler *compared, SDL_GPUTexture *tracks, const float *track_place)
{
    static const struct {
        const char *game;
        float tip[3];
    } seasons[] = {{"autumn", {1.42f, 1.34f, 0.92f}}, {"spring", {1.26f, 1.42f, 0.95f}}, {"summer", {1.36f, 1.40f, 0.95f}}, {"winter", {1.10f, 1.10f, 1.10f}}};
    const way_t *way = way_for(around);
    const ground_map_t *map = &effects_ground;
    if (!way)
        return;
    grass_block_t block = {.to_clip = effects_scene.to_clip, .map_place = {map->middle[0], map->middle[1], 0.5f / map->reach, 2.0f * GROUND_DEEP}, .look = {ways_to_grow[strength].reach, ways_to_grow[strength].height, map->height, effects_scene.seconds}, .breeze = {effects_scene.wind}};
    memcpy(block.eye, effects_scene.eye, sizeof effects_scene.eye);
    memcpy(block.track_place, track_place, sizeof block.track_place);
    memcpy(block.mist, effects_scene.mist, sizeof block.mist);
    memcpy(block.fog, around->fog, sizeof block.fog);
    memcpy(block.to_sun, effects_scene.to_sun, sizeof effects_scene.to_sun);
    for (size_t i = 0; i < SDL_arraysize(seasons); i++)
        if (strstr(options.game, seasons[i].game))
            memcpy(block.season, seasons[i].tip, sizeof seasons[i].tip);
    if (sun) {
        memcpy(block.sun_space, sun->space, sizeof block.sun_space);
        block.to_sun[3] = effects_scene.clear;
        block.shadow[0] = (float)sun->parts;
    }
    const SDL_GPUTextureSamplerBinding pictures[] = {{map->color, plain}, {map->surface, plain}, {map->depth, plain}, {sun_map, compared}, {tracks, repeated}};
    float color[4] = {around->fog_color[0], around->fog_color[1], around->fog_color[2], around->samples > SDL_GPU_SAMPLECOUNT_1 ? 1.0f : 0.0f};
    for (int tufts = 0; tufts < 2; tufts++) {
        float each_meter = tufts ? ways_to_grow[strength].tufts : ways_to_grow[strength].blades;
        if (each_meter <= 0.0f)
            continue;
        SDL_BindGPUGraphicsPipeline(pass, tufts ? way->tufts : way->blades);
        SDL_BindGPUVertexSamplers(pass, 0, pictures, 5);
        if (tufts)
            SDL_BindGPUFragmentSamplers(pass, 0, &(SDL_GPUTextureSamplerBinding){picture, sharp}, 1);
        SDL_PushGPUFragmentUniformData(commands, 0, color, sizeof color);
        draw_tiles(commands, pass, &block, ways_to_grow[strength].reach, each_meter, tufts != 0);
    }
}
