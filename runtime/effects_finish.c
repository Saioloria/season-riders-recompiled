#include "effects_inner.h"

#include <math.h>
#include <string.h>

#include "effect_shaders.h"
#include "log.h"

#pragma code_seg(".r9$m")

#define WAYS 8
#define STEPS 6
#define NOSTALGIA 4.0f

typedef struct {
    float glow[4], sun[4], sun_color[4], lens[4], grade[4], texel[4];
} finish_block_t;

typedef struct {
    SDL_GPUTexture *texture;
    UINT width, height;
    SDL_GPUTextureFormat format;
} canvas_t;

static SDL_GPUDevice *gpu;
static SDL_GPUShader *whole, *down, *up, *sky, *rays, *last;
static SDL_GPUGraphicsPipeline *down_pipeline, *up_pipeline, *sky_pipeline, *rays_pipeline;
static SDL_GPUSampler *plain, *soft;
static struct {
    SDL_GPUGraphicsPipeline *pipeline;
    SDL_GPUTextureFormat format;
    SDL_GPUSampleCount samples;
} ways[WAYS];
static int way_count;
static canvas_t copy, steps[STEPS], beams[2];
static SDL_GPUTexture *source, *deep;
static finish_block_t block;

static SDL_GPUGraphicsPipeline *pipeline_of(SDL_GPUShader *pixel, SDL_GPUTextureFormat format, SDL_GPUSampleCount samples, SDL_GPUTextureFormat depth, bool adds)
{
    const SDL_GPUColorTargetBlendState sum = {SDL_GPU_BLENDFACTOR_ONE, SDL_GPU_BLENDFACTOR_ONE, SDL_GPU_BLENDOP_ADD, SDL_GPU_BLENDFACTOR_ZERO, SDL_GPU_BLENDFACTOR_ONE, SDL_GPU_BLENDOP_ADD, .enable_blend = adds};
    SDL_GPUGraphicsPipeline *made = SDL_CreateGPUGraphicsPipeline(gpu, &(SDL_GPUGraphicsPipelineCreateInfo){.vertex_shader = whole, .fragment_shader = pixel, .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
        .multisample_state = {.sample_count = samples}, .target_info = {.color_target_descriptions = &(SDL_GPUColorTargetDescription){.format = format, .blend_state = sum}, .num_color_targets = 1, .depth_stencil_format = depth, .has_depth_stencil_target = depth != 0}});
    if (!made)
        log_line("effects: a step of the finished picture is missing: %s", SDL_GetError());
    return made;
}

bool finish_start(SDL_GPUDevice *device)
{
    const SDL_GPUTextureFormat wide = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT, narrow = SDL_GPU_TEXTUREFORMAT_R8_UNORM;
    gpu = device;
    whole = SHADER(device, whole_vert, true, 0, 0);
    down = SHADER(device, down_frag, false, 1, 1);
    up = SHADER(device, up_frag, false, 1, 1);
    sky = SHADER(device, sky_frag, false, 2, 1);
    rays = SHADER(device, rays_frag, false, 1, 1);
    last = SHADER(device, finish_frag, false, 5, 1);
    if (!whole || !down || !up || !sky || !rays || !last)
        return false;
    down_pipeline = pipeline_of(down, wide, SDL_GPU_SAMPLECOUNT_1, 0, false);
    up_pipeline = pipeline_of(up, wide, SDL_GPU_SAMPLECOUNT_1, 0, true);
    sky_pipeline = pipeline_of(sky, narrow, SDL_GPU_SAMPLECOUNT_1, 0, false);
    rays_pipeline = pipeline_of(rays, narrow, SDL_GPU_SAMPLECOUNT_1, 0, false);
    plain = SDL_CreateGPUSampler(gpu, &(SDL_GPUSamplerCreateInfo){.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE, .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE});
    soft = SDL_CreateGPUSampler(gpu, &(SDL_GPUSamplerCreateInfo){.min_filter = SDL_GPU_FILTER_LINEAR, .mag_filter = SDL_GPU_FILTER_LINEAR, .address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE, .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE});
    return down_pipeline && up_pipeline && sky_pipeline && rays_pipeline && plain && soft;
}

static bool make(canvas_t *canvas, SDL_GPUTextureFormat format, UINT width, UINT height)
{
    width = SDL_max(width, 1);
    height = SDL_max(height, 1);
    if (canvas->texture && canvas->width == width && canvas->height == height && canvas->format == format)
        return true;
    if (canvas->texture)
        SDL_ReleaseGPUTexture(gpu, canvas->texture);
    *canvas = (canvas_t){effects_map(gpu, format, width, height, false), width, height, format};
    if (!canvas->texture)
        log_line("effects: no room to finish the picture: %s", SDL_GetError());
    return canvas->texture != NULL;
}

static void step_over(SDL_GPUCommandBuffer *commands, const canvas_t *target, SDL_GPUGraphicsPipeline *pipeline, const SDL_GPUTextureSamplerBinding *pictures, Uint32 count, bool adds)
{
    SDL_PushGPUFragmentUniformData(commands, 0, &block, sizeof block);
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(commands, &(SDL_GPUColorTargetInfo){.texture = target->texture, .load_op = adds ? SDL_GPU_LOADOP_LOAD : SDL_GPU_LOADOP_DONT_CARE, .store_op = SDL_GPU_STOREOP_STORE}, 1, NULL);
    SDL_BindGPUGraphicsPipeline(pass, pipeline);
    SDL_BindGPUFragmentSamplers(pass, 0, pictures, count);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
}

static void set_texel(float x, float y, float z, float w)
{
    block.texel[0] = x;
    block.texel[1] = y;
    block.texel[2] = z;
    block.texel[3] = w;
}

static bool make_glow(SDL_GPUCommandBuffer *commands, UINT width, UINT height, float milky)
{
    for (int i = 0; i < STEPS; i++)
        if (!make(&steps[i], SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT, width >> (i + 1), height >> (i + 1)))
            return false;
    for (int i = 0; i < STEPS; i++) {
        UINT from_width = i ? steps[i - 1].width : width, from_height = i ? steps[i - 1].height : height;
        set_texel(1.0f / (float)from_width, 1.0f / (float)from_height, i ? 0.0f : 1.0f, milky);
        step_over(commands, &steps[i], down_pipeline, &(SDL_GPUTextureSamplerBinding){i ? steps[i - 1].texture : source, soft}, 1, false);
    }
    for (int i = STEPS - 1; i > 0; i--) {
        set_texel(1.0f / (float)steps[i].width, 1.0f / (float)steps[i].height, 0.0f, 0.0f);
        step_over(commands, &steps[i - 1], up_pipeline, &(SDL_GPUTextureSamplerBinding){steps[i].texture, soft}, 1, true);
    }
    return true;
}

static bool make_rays(SDL_GPUCommandBuffer *commands, UINT width, UINT height)
{
    for (int i = 0; i < 2; i++)
        if (!make(&beams[i], SDL_GPU_TEXTUREFORMAT_R8_UNORM, width / 4, height / 4))
            return false;
    set_texel(1.0f / (float)width, 1.0f / (float)height, 0.0f, 0.0f);
    step_over(commands, &beams[0], sky_pipeline, (SDL_GPUTextureSamplerBinding[]){{source, soft}, {deep, plain}}, 2, false);
    for (int i = 0; i < 2; i++) {
        set_texel(0.0f, 0.0f, i ? 0.75f / 16.0f : 0.75f, i ? 1.0f : 0.94f);
        step_over(commands, &beams[!i], rays_pipeline, &(SDL_GPUTextureSamplerBinding){beams[i].texture, soft}, 1, false);
    }
    return true;
}

static void find_sun(UINT width, UINT height)
{
    static const float colors[][3] = {[SEASON_AUTUMN] = {1.0f, 0.80f, 0.52f}, [SEASON_WINTER] = {1.0f, 0.93f, 0.82f}, [SEASON_SPRING] = {1.0f, 0.93f, 0.74f}, [SEASON_SUMMER] = {1.0f, 0.88f, 0.62f}};
    const float *sun = effects_scene.sun_shown;
    const D3DMATRIX *m = &effects_scene.to_clip;
    float at[4];
    for (int i = 0; i < 4; i++)
        at[i] = sun[0] * m->m[0][i] + sun[1] * m->m[1][i] + sun[2] * m->m[2][i];
    memcpy(block.sun_color, colors[effects_season()], sizeof colors[0]);
    block.sun[3] = (float)width / (float)height;
    block.sun[2] = at[3] > 0.0f ? block.sun[2] * SDL_clamp((at[3] - 0.35f) / 0.4f, 0.0f, 1.0f) : 0.0f;
    if (at[3] <= 0.0f)
        return;
    block.sun[0] = at[0] / at[3] * 0.5f + 0.5f;
    block.sun[1] = 0.5f - at[1] / at[3] * 0.5f;
}

void finish_prepare(SDL_GPUCommandBuffer *commands, const finish_t *wanted, SDL_GPUTexture *picture, bool readable, SDL_GPUTextureFormat format, UINT width, UINT height)
{
    static const float glows[STRENGTHS] = {0.0f, 0.30f, 0.48f, 0.68f, 0.9f}, beamed[STRENGTHS] = {0.0f, 0.32f, 0.5f, 0.68f, 0.85f}, corners[STRENGTHS] = {0.0f, 0.22f, 0.36f, 0.5f, 0.62f}, blurred[STRENGTHS] = {0.0f, 0.35f, 0.6f, 0.85f, 1.0f},
                       remembered[] = {1.0f, 1.45f, 1.9f}, colored[] = {0.45f, 0.72f, 1.0f}, wet[] = {0.0f, 0.45f, 0.65f, 0.85f};
    bool nostalgic = wanted->filter == FILTER_NOSTALGIA, seen = wanted->depth != NULL;
    source = picture;
    deep = wanted->depth;
    if (!readable) {
        if (!make(&copy, format, width, height)) {
            source = NULL;
            return;
        }
        SDL_BlitGPUTexture(commands, &(SDL_GPUBlitInfo){.source = {.texture = picture, .w = width, .h = height}, .destination = {.texture = copy.texture, .w = width, .h = height}, .load_op = SDL_GPU_LOADOP_DONT_CARE});
        source = copy.texture;
    }
    memset(&block, 0, sizeof block);
    block.glow[0] = SDL_max(glows[wanted->bloom], nostalgic ? remembered[wanted->strength] : 0.0f);
    block.glow[2] = nostalgic ? 0.30f * colored[wanted->strength] : 0.0f;
    block.glow[3] = SDL_max(corners[wanted->vignette], nostalgic ? 0.40f * colored[wanted->strength] : 0.0f);
    block.sun[2] = seen ? beamed[wanted->rays] : 0.0f;
    block.lens[0] = effects_scene.projection.m[3][2];
    block.lens[1] = effects_scene.projection.m[2][2];
    block.lens[2] = seen ? blurred[wanted->focus] : 0.0f;
    block.grade[0] = nostalgic ? NOSTALGIA : (float)effects_season();
    block.grade[1] = wanted->filter ? colored[wanted->strength] : 0.0f;
    block.grade[2] = wet[wanted->rain];
    if (block.sun[2] > 0.0f)
        find_sun(width, height);
    if (block.sun[2] > 0.0f && !make_rays(commands, width, height))
        block.sun[2] = 0.0f;
    if (block.glow[0] > 0.0f && !make_glow(commands, width, height, nostalgic ? 0.17f : 0.02f))
        block.glow[0] = 0.0f;
    block.glow[0] /= (float)STEPS * 0.62f;
    set_texel(1.0f / (float)width, 1.0f / (float)height, 0.0f, 0.0f);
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
    return ways[way_count++].pipeline = pipeline_of(last, around->format, around->samples, around->depth, false);
}

void finish_make_ready(const surroundings_t *around)
{
    way_for(around);
}

void finish_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const surroundings_t *around, SDL_GPUTexture *white)
{
    SDL_GPUGraphicsPipeline *pipeline = way_for(around);
    if (!source || !pipeline)
        return;
    SDL_BindGPUGraphicsPipeline(pass, pipeline);
    SDL_BindGPUFragmentSamplers(pass, 0, (SDL_GPUTextureSamplerBinding[]){{source, soft}, {steps[0].texture ? steps[0].texture : white, soft}, {steps[STEPS - 1].texture ? steps[STEPS - 1].texture : white, soft},
                                {beams[0].texture ? beams[0].texture : white, soft}, {deep ? deep : white, plain}}, 5);
    SDL_PushGPUFragmentUniformData(commands, 0, &block, sizeof block);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
}
