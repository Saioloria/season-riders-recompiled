#include "looks_inner.h"

#include <string.h>

#include "film.h"
#include "focus.h"
#include "log.h"
#include "look_shaders.h"

#pragma code_seg(".r9$m")

#define PIPELINES 8

typedef struct {
    D3DMATRIX to_clip;
    float eye[4], right[4], up[4], box[4], fall[4], shape[4];
} air_block_t;

typedef struct {
    D3DMATRIX roof_space;
    float color[4], type[4];
} air_look_t;

typedef struct {
    SDL_GPUTextureFormat format, depth;
    SDL_GPUSampleCount samples;
    SDL_GPUGraphicsPipeline *pipeline;
} air_pipeline_t;

static SDL_GPUDevice *gpu;
static SDL_GPUShader *air_vertex, *air_pixel;
static air_pipeline_t pipelines[PIPELINES];
static int pipeline_count;

bool air_start(SDL_GPUDevice *device)
{
    gpu = device;
    air_vertex = SHADER(air_vert, true, 0, 1);
    air_pixel = SHADER(air_frag, false, 1, 1);
    return air_vertex && air_pixel;
}

float air_seconds(void)
{
    static uint64_t last;
    static double passed;
    uint64_t now = film_nanoseconds();
    if (last && focus_shows_world())
        passed += SDL_min((double)(now - last) / 1e9, 0.1);
    last = now;
    return (float)SDL_fmod(passed, 3600.0);
}

static SDL_GPUGraphicsPipeline *pipeline_for(SDL_GPUTextureFormat format, SDL_GPUSampleCount samples, SDL_GPUTextureFormat depth)
{
    for (int i = 0; i < pipeline_count; i++)
        if (pipelines[i].format == format && pipelines[i].samples == samples && pipelines[i].depth == depth)
            return pipelines[i].pipeline;
    if (pipeline_count == PIPELINES)
        return NULL;
    const SDL_GPUColorTargetBlendState blend = {.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA, .dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, .color_blend_op = SDL_GPU_BLENDOP_ADD,
                                                .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO, .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE, .alpha_blend_op = SDL_GPU_BLENDOP_ADD, .enable_blend = true};
    SDL_GPUGraphicsPipeline *made = SDL_CreateGPUGraphicsPipeline(gpu, &(SDL_GPUGraphicsPipelineCreateInfo){
        .vertex_shader = air_vertex, .fragment_shader = air_pixel, .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, .multisample_state = {.sample_count = samples},
        .depth_stencil_state = {.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL, .enable_depth_test = depth != 0},
        .target_info = {.color_target_descriptions = &(SDL_GPUColorTargetDescription){.format = format, .blend_state = blend}, .num_color_targets = 1, .depth_stencil_format = depth, .has_depth_stencil_target = depth != 0}});
    if (!made)
        log_line("looks: nothing in the air: %s", SDL_GetError());
    pipelines[pipeline_count++] = (air_pipeline_t){format, depth, samples, made};
    return made;
}

void air_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const air_t *air, SDL_GPUTextureFormat format, SDL_GPUSampleCount samples, SDL_GPUTextureFormat depth)
{
    SDL_GPUGraphicsPipeline *pipeline = pipeline_for(format, samples, depth);
    if (!pipeline || !air->count)
        return;
    air_block_t block = {.to_clip = *air->to_clip, .box = {air->box[0], air->box[1], air->box[2]}, .fall = {air->fall[0], air->fall[1], air->fall[2], air->seconds}, .shape = {air->size, air->sway, (float)air->type, air->level}};
    air_look_t look = {.roof_space = *air->roof_space, .type = {(float)air->type}};
    memcpy(block.eye, air->eye, sizeof air->eye);
    for (int i = 0; i < 3; i++) {
        block.right[i] = air->view->m[i][0];
        block.up[i] = air->view->m[i][1];
    }
    memcpy(look.color, air->color, sizeof look.color);
    SDL_BindGPUGraphicsPipeline(pass, pipeline);
    SDL_BindGPUFragmentSamplers(pass, 0, &(SDL_GPUTextureSamplerBinding){air->roof, air->compared}, 1);
    SDL_PushGPUVertexUniformData(commands, 0, &block, sizeof block);
    SDL_PushGPUFragmentUniformData(commands, 0, &look, sizeof look);
    SDL_DrawGPUPrimitives(pass, 6, air->count, 0, 0);
}
