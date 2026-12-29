#include "looks_inner.h"

#include <math.h>
#include <string.h>

#include "log.h"
#include "look_shaders.h"

#pragma code_seg(".r9$m")

#define PIPELINES 8
#define TILE 4.0f
#define REACH 34.0f
#define MOST 4200.0f

typedef struct {
    D3DMATRIX to_clip;
    float map_place[4], eye[4], tile[4], wind[4], look[4], track_place[4], fog[4];
} grass_block_t;

typedef struct {
    SDL_GPUTextureFormat format, depth;
    SDL_GPUSampleCount samples;
    SDL_GPUGraphicsPipeline *pipeline;
} grass_pipeline_t;

static SDL_GPUDevice *gpu;
static SDL_GPUShader *grass_vertex, *grass_pixel;
static grass_pipeline_t pipelines[PIPELINES];
static int pipeline_count;

bool grass_start(SDL_GPUDevice *device)
{
    gpu = device;
    grass_vertex = SHADER(grass_vert, true, 4, 1);
    grass_pixel = SHADER(grass_frag, false, 0, 1);
    return grass_vertex && grass_pixel;
}

static SDL_GPUGraphicsPipeline *pipeline_for(SDL_GPUTextureFormat format, SDL_GPUSampleCount samples, SDL_GPUTextureFormat depth)
{
    for (int i = 0; i < pipeline_count; i++)
        if (pipelines[i].format == format && pipelines[i].samples == samples && pipelines[i].depth == depth)
            return pipelines[i].pipeline;
    if (pipeline_count == PIPELINES)
        return NULL;
    SDL_GPUGraphicsPipeline *made = SDL_CreateGPUGraphicsPipeline(gpu, &(SDL_GPUGraphicsPipelineCreateInfo){
        .vertex_shader = grass_vertex, .fragment_shader = grass_pixel, .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP, .multisample_state = {.sample_count = samples}, .rasterizer_state = {.enable_depth_clip = true},
        .depth_stencil_state = {.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL, .enable_depth_test = depth != 0, .enable_depth_write = depth != 0},
        .target_info = {.color_target_descriptions = &(SDL_GPUColorTargetDescription){.format = format}, .num_color_targets = 1, .depth_stencil_format = depth, .has_depth_stencil_target = depth != 0}});
    if (!made)
        log_line("looks: no grass: %s", SDL_GetError());
    pipelines[pipeline_count++] = (grass_pipeline_t){format, depth, samples, made};
    return made;
}

static bool is_seen(const grass_t *grass, float x, float z)
{
    const float radius = TILE * 0.71f + 4.0f, wide = grass->projection->m[0][0];
    float place[3] = {x + TILE / 2.0f, grass->eye[1], z + TILE / 2.0f}, at[3];
    for (int i = 0; i < 3; i++)
        at[i] = place[0] * grass->view->m[0][i] + place[1] * grass->view->m[1][i] + place[2] * grass->view->m[2][i] + grass->view->m[3][i];
    if (at[0] * at[0] + at[1] * at[1] + at[2] * at[2] < 100.0f)
        return at[2] > -radius;
    return at[2] > -radius && fabsf(at[0]) * wide - radius * sqrtf(1.0f + wide * wide) < at[2];
}

void grass_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const grass_t *grass, SDL_GPUTextureFormat format, SDL_GPUSampleCount samples, SDL_GPUTextureFormat depth)
{
    SDL_GPUGraphicsPipeline *pipeline = pipeline_for(format, samples, depth);
    if (!pipeline)
        return;
    const float full = MOST * grass->amount;
    grass_block_t block = {.to_clip = *grass->to_clip, .tile = {0, 0, TILE, full}, .wind = {grass->seconds, 0.55f + grass->breeze, 0.8f, 0.6f}, .look = {grass->amount, (float)grass->season, 0, REACH}};
    memcpy(block.map_place, grass->map_place, sizeof block.map_place);
    memcpy(block.eye, grass->eye, sizeof grass->eye);
    memcpy(block.track_place, grass->track_place, sizeof block.track_place);
    memcpy(block.fog, grass->fog, sizeof block.fog);
    SDL_BindGPUGraphicsPipeline(pass, pipeline);
    SDL_BindGPUVertexSamplers(pass, 0, grass->pictures, 4);
    SDL_PushGPUFragmentUniformData(commands, 0, grass->fog_color, 4 * sizeof(float));
    int from_x = (int)floorf((grass->eye[0] - REACH) / TILE), to_x = (int)floorf((grass->eye[0] + REACH) / TILE), from_z = (int)floorf((grass->eye[2] - REACH) / TILE), to_z = (int)floorf((grass->eye[2] + REACH) / TILE);
    for (int j = from_z; j <= to_z; j++)
        for (int i = from_x; i <= to_x; i++) {
            float x = (float)i * TILE, z = (float)j * TILE, side = SDL_max(fabsf(x + TILE / 2.0f - grass->eye[0]) - TILE / 2.0f, 0.0f), along = SDL_max(fabsf(z + TILE / 2.0f - grass->eye[2]) - TILE / 2.0f, 0.0f);
            float away = sqrtf(side * side + along * along);
            if (away >= REACH || !is_seen(grass, x, z))
                continue;
            float keep = SDL_max(powf(1.0f - away / REACH, 1.6f), 0.05f);
            Uint32 corners = away < 7.0f ? 7 : away < 16.0f ? 5 : 3;
            block.tile[0] = x;
            block.tile[1] = z;
            block.look[2] = (float)corners;
            SDL_PushGPUVertexUniformData(commands, 0, &block, sizeof block);
            SDL_DrawGPUPrimitives(pass, corners, (Uint32)(full * keep), 0, 0);
        }
}
