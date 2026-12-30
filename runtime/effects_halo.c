#include "effects_inner.h"

#include <string.h>

#include "effect_shaders.h"
#include "log.h"

#pragma code_seg(".r9$m")

#define WAYS 8
#define LEAST_WIDE 0.45f
#define WIDER 2.0f

typedef struct {
    D3DMATRIX to_clip;
    float right[4], up[4], eye[4], lamps[LAMPS][4], sizes[LAMPS][4], fog[4], look[4];
} halo_block_t;

static SDL_GPUDevice *gpu;
static SDL_GPUShader *vertex, *pixel;
static struct {
    SDL_GPUGraphicsPipeline *pipeline;
    SDL_GPUTextureFormat format;
    SDL_GPUSampleCount samples;
} ways[WAYS];
static int way_count;

bool halo_start(SDL_GPUDevice *device)
{
    gpu = device;
    vertex = SHADER(device, halo_vert, true, 0, 1);
    pixel = SHADER(device, halo_frag, false, 0, 0);
    return vertex && pixel;
}

static SDL_GPUGraphicsPipeline *way_for(const surroundings_t *around)
{
    for (int i = 0; i < way_count; i++)
        if (ways[i].format == around->format && ways[i].samples == around->samples)
            return ways[i].pipeline;
    if (way_count == WAYS)
        return NULL;
    ways[way_count].format = around->format;
    ways[way_count].samples = around->samples;
    return ways[way_count++].pipeline = SDL_CreateGPUGraphicsPipeline(gpu, &(SDL_GPUGraphicsPipelineCreateInfo){.vertex_shader = vertex, .fragment_shader = pixel, .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP,
        .rasterizer_state = {.enable_depth_clip = true}, .multisample_state = {.sample_count = around->samples}, .depth_stencil_state = {.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL, .enable_depth_test = true},
        .target_info = {.color_target_descriptions = &(SDL_GPUColorTargetDescription){.format = around->format, .blend_state = {SDL_GPU_BLENDFACTOR_ONE, SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_GPU_BLENDOP_ADD,
            SDL_GPU_BLENDFACTOR_ZERO, SDL_GPU_BLENDFACTOR_ONE, SDL_GPU_BLENDOP_ADD, .enable_blend = true}}, .num_color_targets = 1, .depth_stencil_format = around->depth, .has_depth_stencil_target = true}});
}

void halo_make_ready(const surroundings_t *around)
{
    way_for(around);
}

void halo_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const lamp_t *lamps, int count, float strength, const surroundings_t *around)
{
    const D3DMATRIX *view = &effects_scene.view;
    SDL_GPUGraphicsPipeline *pipeline = count ? way_for(around) : NULL;
    if (!pipeline)
        return;
    halo_block_t block = {.to_clip = effects_scene.to_clip, .right = {view->m[0][0], view->m[1][0], view->m[2][0]}, .up = {view->m[0][1], view->m[1][1], view->m[2][1]}, .look = {strength}};
    memcpy(block.eye, effects_scene.eye, sizeof effects_scene.eye);
    memcpy(block.fog, around->fog, sizeof block.fog);
    for (int i = 0; i < count; i++) {
        memcpy(block.lamps[i], lamps[i].place, sizeof lamps[i].place);
        block.lamps[i][3] = lamps[i].strength;
        block.sizes[i][0] = LEAST_WIDE + WIDER * lamps[i].size;
    }
    SDL_BindGPUGraphicsPipeline(pass, pipeline);
    SDL_PushGPUVertexUniformData(commands, 0, &block, sizeof block);
    SDL_DrawGPUPrimitives(pass, 4, (Uint32)count, 0, 0);
}
