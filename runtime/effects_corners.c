#include "effects_inner.h"

#include "effect_shaders.h"
#include "log.h"

#pragma code_seg(".r9$m")

typedef struct {
    float lens[4], size[4], way[4];
} corners_block_t;

static SDL_GPUDevice *gpu;
static SDL_GPUShader *whole, *corners, *smooth;
static SDL_GPUGraphicsPipeline *corners_pipeline, *smooth_pipeline;
static SDL_GPUTexture *depth_map, *rough_map, *half_map, *shade_map;
static SDL_GPUSampler *plain;
static UINT map_width, map_height;

static SDL_GPUGraphicsPipeline *whole_pipeline(SDL_GPUShader *pixel)
{
    return SDL_CreateGPUGraphicsPipeline(gpu, &(SDL_GPUGraphicsPipelineCreateInfo){.vertex_shader = whole, .fragment_shader = pixel, .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
                                         .target_info = {.color_target_descriptions = &(SDL_GPUColorTargetDescription){.format = SDL_GPU_TEXTUREFORMAT_R8_UNORM}, .num_color_targets = 1}});
}

bool corners_start(SDL_GPUDevice *device)
{
    gpu = device;
    whole = SHADER(device, whole_vert, true, 0, 0);
    corners = SHADER(device, corners_frag, false, 1, 1);
    smooth = SHADER(device, smooth_frag, false, 2, 1);
    if (!whole || !corners || !smooth)
        return false;
    corners_pipeline = whole_pipeline(corners);
    smooth_pipeline = whole_pipeline(smooth);
    plain = SDL_CreateGPUSampler(gpu, &(SDL_GPUSamplerCreateInfo){.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE, .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE});
    return corners_pipeline && smooth_pipeline && plain;
}

static bool make_maps(UINT width, UINT height)
{
    if (width == map_width && height == map_height)
        return shade_map != NULL;
    SDL_GPUTexture **const maps[] = {&depth_map, &rough_map, &half_map, &shade_map};
    bool ok = true;
    for (int i = 0; i < 4; i++) {
        if (*maps[i])
            SDL_ReleaseGPUTexture(gpu, *maps[i]);
        *maps[i] = effects_map(gpu, i ? SDL_GPU_TEXTUREFORMAT_R8_UNORM : SDL_GPU_TEXTUREFORMAT_D32_FLOAT, width, height, !i);
        ok &= *maps[i] != NULL;
    }
    map_width = width;
    map_height = height;
    return ok;
}

static void draw_whole(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *target, SDL_GPUGraphicsPipeline *pipeline, const SDL_GPUTextureSamplerBinding *pictures, Uint32 count, const corners_block_t *block)
{
    SDL_PushGPUFragmentUniformData(commands, 0, block, sizeof *block);
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(commands, &(SDL_GPUColorTargetInfo){.texture = target, .load_op = SDL_GPU_LOADOP_DONT_CARE, .store_op = SDL_GPU_STOREOP_STORE}, 1, NULL);
    SDL_BindGPUGraphicsPipeline(pass, pipeline);
    SDL_BindGPUFragmentSamplers(pass, 0, pictures, count);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
}

SDL_GPUTexture *corners_depth(SDL_GPUCommandBuffer *commands, SDL_GPUBuffer *nothing)
{
    UINT width = SDL_max(effects_scene.width / 2, 1), height = SDL_max(effects_scene.height / 2, 1);
    if (!make_maps(width, height))
        return NULL;
    things_seen(commands, depth_map, width, height, nothing);
    return depth_map;
}

SDL_GPUTexture *corners_draw(SDL_GPUCommandBuffer *commands, strength_t strength, SDL_GPUBuffer *nothing, SDL_GPUTexture **depth)
{
    const D3DMATRIX *lens = &effects_scene.projection;
    UINT part = strength == STRENGTH_ULTRA ? 1 : 2, width = SDL_max(effects_scene.width / part, 1), height = SDL_max(effects_scene.height / part, 1);
    if (!make_maps(width, height)) {
        log_line("effects: no room for the corners: %s", SDL_GetError());
        return NULL;
    }
    corners_block_t block = {.lens = {lens->m[3][2], lens->m[2][2], lens->m[0][0], lens->m[1][1]}, .size = {1.0f / (float)width, 1.0f / (float)height, strength == STRENGTH_ULTRA ? 20.0f : 12.0f}, .way = {1.0f}};
    things_seen(commands, depth_map, width, height, nothing);
    draw_whole(commands, rough_map, corners_pipeline, &(SDL_GPUTextureSamplerBinding){depth_map, plain}, 1, &block);
    draw_whole(commands, half_map, smooth_pipeline, (SDL_GPUTextureSamplerBinding[]){{rough_map, plain}, {depth_map, plain}}, 2, &block);
    block.way[0] = 0.0f;
    block.way[1] = 1.0f;
    draw_whole(commands, shade_map, smooth_pipeline, (SDL_GPUTextureSamplerBinding[]){{half_map, plain}, {depth_map, plain}}, 2, &block);
    *depth = depth_map;
    return shade_map;
}
