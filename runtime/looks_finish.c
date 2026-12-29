#include "looks_inner.h"

#include <string.h>

#include "log.h"
#include "look_shaders.h"
#include "options.h"

#pragma code_seg(".r9$m")

#define PIPELINES 8

typedef struct {
    float amount[4], sun_at[4], sun_color[4], gain[4], texel[4];
} finish_block_t;

typedef struct {
    SDL_GPUTextureFormat format, depth;
    SDL_GPUSampleCount samples;
    SDL_GPUGraphicsPipeline *pipeline;
} finish_pipeline_t;

typedef struct {
    const char *game;
    float sun[3], gain[4];
} season_t;

static const season_t seasons[] = {
    {"autumn", {1.0f, 0.80f, 0.52f}, {1.045f, 1.0f, 0.90f, 1.08f}},
    {"winter", {1.0f, 0.90f, 0.76f}, {0.955f, 1.0f, 1.07f, 1.0f}},
    {"spring", {1.0f, 0.93f, 0.74f}, {1.0f, 1.03f, 0.97f, 1.12f}},
    {"summer", {1.0f, 0.88f, 0.62f}, {1.05f, 1.02f, 0.95f, 1.12f}},
};

static SDL_GPUDevice *gpu;
static SDL_GPUShader *whole_vertex, *bright_pixel, *blur_pixel, *rays_pixel, *finish_pixel;
static SDL_GPUGraphicsPipeline *bright_pipeline, *blur_pipeline, *rays_pipeline;
static finish_pipeline_t pipelines[PIPELINES];
static int pipeline_count;
static SDL_GPUTexture *copy, *small[2], *source;
static UINT copy_width, copy_height, small_width, small_height;
static finish_block_t block;
static finish_t wanted;

static SDL_GPUGraphicsPipeline *pipeline_of(SDL_GPUShader *pixel, SDL_GPUTextureFormat format, SDL_GPUSampleCount samples, SDL_GPUTextureFormat depth)
{
    return SDL_CreateGPUGraphicsPipeline(gpu, &(SDL_GPUGraphicsPipelineCreateInfo){.vertex_shader = whole_vertex, .fragment_shader = pixel, .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
                                         .multisample_state = {.sample_count = samples},
                                         .target_info = {.color_target_descriptions = &(SDL_GPUColorTargetDescription){.format = format}, .num_color_targets = 1, .depth_stencil_format = depth, .has_depth_stencil_target = depth != 0}});
}

bool finish_start(SDL_GPUDevice *device, SDL_GPUShader *whole)
{
    const SDL_GPUTextureFormat format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    gpu = device;
    whole_vertex = whole;
    bright_pixel = SHADER(bright_frag, false, 2, 1);
    blur_pixel = SHADER(blur_frag, false, 1, 1);
    rays_pixel = SHADER(rays_frag, false, 1, 1);
    finish_pixel = SHADER(finish_frag, false, 2, 1);
    if (!bright_pixel || !blur_pixel || !rays_pixel || !finish_pixel)
        return false;
    bright_pipeline = pipeline_of(bright_pixel, format, SDL_GPU_SAMPLECOUNT_1, 0);
    blur_pipeline = pipeline_of(blur_pixel, format, SDL_GPU_SAMPLECOUNT_1, 0);
    rays_pipeline = pipeline_of(rays_pixel, format, SDL_GPU_SAMPLECOUNT_1, 0);
    return bright_pipeline && blur_pipeline && rays_pipeline;
}

static bool make(SDL_GPUTexture **texture, SDL_GPUTextureFormat format, UINT width, UINT height)
{
    if (*texture)
        SDL_ReleaseGPUTexture(gpu, *texture);
    *texture = looks_map(format, width, height, false);
    if (!*texture)
        log_line("looks: no room to finish the picture: %s", SDL_GetError());
    return *texture != NULL;
}

static void pass_over(SDL_GPUCommandBuffer *commands, SDL_GPUGraphicsPipeline *pipeline, int from, float x, float y)
{
    block.texel[2] = x / (float)small_width;
    block.texel[3] = y / (float)small_height;
    SDL_PushGPUFragmentUniformData(commands, 0, &block, sizeof block);
    looks_whole(commands, small[!from], pipeline, &(SDL_GPUTextureSamplerBinding){small[from], wanted.soft}, 1);
}

void finish_prepare(SDL_GPUCommandBuffer *commands, const finish_t *now, SDL_GPUTexture *picture, bool readable, SDL_GPUTextureFormat format, UINT width, UINT height)
{
    const season_t *season = &seasons[0];
    wanted = *now;
    for (size_t i = 0; i < SDL_arraysize(seasons); i++)
        if (strstr(options.game, seasons[i].game))
            season = &seasons[i];
    block = (finish_block_t){.amount = {wanted.glow, wanted.colors}, .sun_at = {wanted.sun_x, wanted.sun_y, wanted.sun_seen, wanted.wide}, .texel = {1.0f / (float)width, 1.0f / (float)height}};
    memcpy(block.sun_color, season->sun, sizeof season->sun);
    memcpy(block.gain, season->gain, sizeof season->gain);
    source = picture;
    if (!readable) {
        if ((!copy || copy_width != width || copy_height != height) && !make(&copy, format, width, height))
            return;
        copy_width = width;
        copy_height = height;
        source = copy;
        SDL_BlitGPUTexture(commands, &(SDL_GPUBlitInfo){.source = {.texture = picture, .w = width, .h = height}, .destination = {.texture = copy, .w = width, .h = height}, .load_op = SDL_GPU_LOADOP_DONT_CARE});
    }
    UINT quarter_width = SDL_max(width / 4, 1), quarter_height = SDL_max(height / 4, 1);
    if (!small[1] || small_width != quarter_width || small_height != quarter_height) {
        if (!make(&small[0], SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, quarter_width, quarter_height) || !make(&small[1], SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, quarter_width, quarter_height))
            return;
        small_width = quarter_width;
        small_height = quarter_height;
    }
    if (wanted.glow <= 0.0f)
        return;
    SDL_PushGPUFragmentUniformData(commands, 0, &block, sizeof block);
    looks_whole(commands, small[0], bright_pipeline, (SDL_GPUTextureSamplerBinding[]){{source, wanted.soft}, {wanted.depth, wanted.plain}}, 2);
    pass_over(commands, rays_pipeline, 0, 0.0f, 0.0f);
    for (int i = 0; i < 2; i++) {
        pass_over(commands, blur_pipeline, 1, 1.0f + (float)i * 1.5f, 0.0f);
        pass_over(commands, blur_pipeline, 0, 0.0f, 1.0f + (float)i * 1.5f);
    }
}

void finish_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, SDL_GPUTextureFormat format, SDL_GPUSampleCount samples, SDL_GPUTextureFormat depth)
{
    int i = 0;
    if (!source || !small[1])
        return;
    while (i < pipeline_count && (pipelines[i].format != format || pipelines[i].samples != samples || pipelines[i].depth != depth))
        i++;
    if (i == PIPELINES)
        return;
    if (i == pipeline_count)
        pipelines[pipeline_count++] = (finish_pipeline_t){format, depth, samples, pipeline_of(finish_pixel, format, samples, depth)};
    if (!pipelines[i].pipeline)
        return;
    SDL_BindGPUGraphicsPipeline(pass, pipelines[i].pipeline);
    SDL_BindGPUFragmentSamplers(pass, 0, (SDL_GPUTextureSamplerBinding[]){{source, wanted.plain}, {small[1], wanted.soft}}, 2);
    SDL_PushGPUFragmentUniformData(commands, 0, &block, sizeof block);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
}
