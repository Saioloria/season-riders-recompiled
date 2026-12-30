#include "effects.h"
#include "effects_inner.h"

#include <string.h>

#include "effect_shaders.h"
#include "log.h"
#include "options.h"
#include "quality.h"
#include "start.h"

#pragma code_seg(".r9$m")

typedef struct {
    float sun_space[SUN_PARTS][16], reach[4], to_sun[4], shadow[4], light[4], screen[4], lens[4], sky[4], earth[4], shown[4];
} effect_block_t;

scene_view_t effects_scene = {.frame = 1};

static SDL_GPUDevice *gpu;
static SDL_GPUTexture *sun_map, *shade_map, *depth_map;
static SDL_GPUSampler *compared, *plain;
static int sun_width;
static bool possible, on, shows_kinds;
static int levels[SCENE_LOOKS];
static sun_t sun;
static effect_block_t block;

SDL_GPUShader *effects_shader(SDL_GPUDevice *device, bool vertex, Uint32 samplers, Uint32 blocks, const unsigned char *spirv, size_t spirv_size, const unsigned char *dxbc, size_t dxbc_size, const unsigned char *msl, size_t msl_size)
{
    SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(device);
    SDL_GPUShaderCreateInfo info = {.stage = vertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT, .num_samplers = samplers, .num_uniform_buffers = blocks, .entrypoint = "main"};
    if (formats & SDL_GPU_SHADERFORMAT_SPIRV) {
        info.format = SDL_GPU_SHADERFORMAT_SPIRV;
        info.code = spirv;
        info.code_size = spirv_size;
    } else if (formats & SDL_GPU_SHADERFORMAT_DXBC) {
        info.format = SDL_GPU_SHADERFORMAT_DXBC;
        info.code = dxbc;
        info.code_size = dxbc_size;
    } else {
        info.format = SDL_GPU_SHADERFORMAT_MSL;
        info.code = msl;
        info.code_size = msl_size;
        info.entrypoint = "main0";
    }
    return SDL_CreateGPUShader(device, &info);
}

SDL_GPUTexture *effects_map(SDL_GPUDevice *device, SDL_GPUTextureFormat format, UINT width, UINT height, bool depth)
{
    return SDL_CreateGPUTexture(device, &(SDL_GPUTextureCreateInfo){.type = SDL_GPU_TEXTURETYPE_2D, .format = format, .width = width, .height = height, .layer_count_or_depth = 1, .num_levels = 1,
                                .usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | (depth ? SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET : SDL_GPU_TEXTUREUSAGE_COLOR_TARGET)});
}

float effects_dot(const float *a, const float *b)
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

D3DMATRIX effects_times(const D3DMATRIX *a, const D3DMATRIX *b)
{
    D3DMATRIX result;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            result.m[i][j] = a->m[i][0] * b->m[0][j] + a->m[i][1] * b->m[1][j] + a->m[i][2] * b->m[2][j] + a->m[i][3] * b->m[3][j];
    return result;
}

bool effects_start(SDL_GPUDevice *device, effect_shaders_t *shaders)
{
    const SDL_GPUTextureFormat deep = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
    gpu = device;
    shaders->vertex = SHADER(device, world_vert, true, 0, 1);
    shaders->pixel = SHADER(device, world_frag, false, EFFECT_SAMPLERS, 2);
    shaders->ground = SHADER(device, ground_frag, false, EFFECT_SAMPLERS, 2);
    plain = SDL_CreateGPUSampler(gpu, &(SDL_GPUSamplerCreateInfo){.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE, .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE});
    compared = SDL_CreateGPUSampler(gpu, &(SDL_GPUSamplerCreateInfo){.min_filter = SDL_GPU_FILTER_LINEAR, .mag_filter = SDL_GPU_FILTER_LINEAR, .address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
                                     .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE, .compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL, .enable_compare = true});
    possible = shaders->vertex && shaders->pixel && shaders->ground && plain && compared && things_start(device) && corners_start(device) &&
               SDL_GPUTextureSupportsFormat(gpu, deep, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
    if (!possible)
        log_line("effects: not possible here: %s", SDL_GetError());
    return possible;
}

bool effects_possible(void)
{
    return possible && !options.original;
}

bool effects_on(void)
{
    return on;
}

bool effects_shadows(void)
{
    return on && levels[SCENE_SHADOWS];
}

bool effects_need_things(void)
{
    return on && (levels[SCENE_SHADOWS] || levels[SCENE_LIGHT] >= STRENGTH_HIGH);
}

void effects_show_kinds(bool show)
{
    shows_kinds = show;
}

void effects_frame(void)
{
    int most = 0;
    memcpy(levels, quality_looks(), sizeof levels);
    for (int i = 0; i < SCENE_LOOKS; i++)
        most = SDL_max(most, levels[i]);
    bool now = effects_possible() && start_in_game() && ((most && quality_wants_looks()) || shows_kinds);
    if (now != on)
        log_line("effects: %s", now ? "on" : "off");
    on = now;
    things_frame(effects_need_things());
    effects_scene.seen = effects_scene.prepared = false;
    effects_scene.frame++;
}

static void tint(float *color, const float *from, float brightness)
{
    float gray = from[0] * 0.3f + from[1] * 0.59f + from[2] * 0.11f;
    for (int i = 0; i < 3; i++)
        color[i] = gray > 0.0f ? brightness * (0.8f + 0.2f * from[i] / gray) : brightness;
}

static void fill_block(void)
{
    static const float earth[3] = {0.55f, 0.50f, 0.40f}, softness[STRENGTHS] = {0.0f, 2.4f, 1.8f, 1.35f, 1.35f};
    strength_t shadows = (strength_t)levels[SCENE_SHADOWS], light = (strength_t)levels[SCENE_LIGHT];
    memset(&block, 0, sizeof block);
    if (shadows) {
        sun_aim(&sun, shadows);
        memcpy(block.sun_space, sun.space, sizeof block.sun_space);
        memcpy(block.reach, sun.reach, sizeof sun.reach);
        block.shadow[0] = (float)sun.parts;
        block.shadow[1] = 1.0f / (float)sun.size;
        block.shadow[2] = softness[shadows];
        block.shadow[3] = shadows == STRENGTH_LIGHT ? 1.0f : 2.0f;
    }
    memcpy(block.to_sun, effects_scene.to_sun, sizeof effects_scene.to_sun);
    block.to_sun[3] = shadows ? 1.0f : 0.0f;
    block.light[0] = light ? 1.0f : 0.0f;
    block.light[1] = light >= STRENGTH_MEDIUM ? 1.0f : 0.0f;
    block.screen[0] = 1.0f / (float)effects_scene.width;
    block.screen[1] = 1.0f / (float)effects_scene.height;
    block.lens[0] = effects_scene.projection.m[3][2];
    block.lens[1] = effects_scene.projection.m[2][2];
    tint(block.sky, effects_scene.sky, 1.12f);
    tint(block.earth, earth, 0.80f);
    block.shown[0] = shows_kinds ? 1.0f : 0.0f;
}

bool effects_view(const D3DMATRIX *view, const D3DMATRIX *projection, const D3DVECTOR *light, const float *sky, UINT width, UINT height)
{
    scene_view_t *scene = &effects_scene;
    if (scene->seen)
        return !memcmp(&scene->view, view, sizeof *view) && !memcmp(&scene->projection, projection, sizeof *projection);
    scene->seen = true;
    scene->view = *view;
    scene->projection = *projection;
    scene->width = width;
    scene->height = height;
    scene->to_clip = effects_times(view, projection);
    for (int i = 0; i < 4; i++) {
        scene->to_clip.m[i][0] += scene->to_clip.m[i][3] / (float)width;
        scene->to_clip.m[i][1] -= scene->to_clip.m[i][3] / (float)height;
    }
    for (int i = 0; i < 3; i++)
        scene->eye[i] = -(view->m[3][0] * view->m[i][0] + view->m[3][1] * view->m[i][1] + view->m[3][2] * view->m[i][2]);
    memcpy(scene->sky, sky, sizeof scene->sky);
    sun_find(light);
    fill_block();
    return on;
}

static bool make_sun_map(void)
{
    if (sun_width == sun.size * sun.parts)
        return sun_map != NULL;
    if (sun_map)
        SDL_ReleaseGPUTexture(gpu, sun_map);
    sun_width = sun.size * sun.parts;
    sun_map = effects_map(gpu, SDL_GPU_TEXTUREFORMAT_D32_FLOAT, (UINT)sun_width, (UINT)sun.size, true);
    if (!sun_map)
        log_line("effects: no room for shadows: %s", SDL_GetError());
    return sun_map != NULL;
}

void effects_prepare(SDL_GPUCommandBuffer *commands, SDL_GPUBuffer *nothing)
{
    if (!on || !effects_scene.seen)
        return;
    if (levels[SCENE_SHADOWS] && make_sun_map())
        things_from_sun(commands, sun_map, &sun, nothing);
    else
        block.to_sun[3] = 0.0f;
    shade_map = levels[SCENE_LIGHT] >= STRENGTH_HIGH ? corners_draw(commands, (strength_t)levels[SCENE_LIGHT], nothing, &depth_map) : NULL;
    block.light[2] = shade_map ? 1.0f : 0.0f;
    things_drawn();
    effects_scene.prepared = true;
}

void effects_bind(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, SDL_GPUTexture *white)
{
    static SDL_GPUTexture *no_sun;
    if (!on || !effects_scene.seen)
        return;
    if (!no_sun)
        no_sun = effects_map(gpu, SDL_GPU_TEXTUREFORMAT_D32_FLOAT, 1, 1, true);
    SDL_BindGPUFragmentSamplers(pass, 9, (SDL_GPUTextureSamplerBinding[]){{sun_map ? sun_map : no_sun, compared}, {shade_map ? shade_map : white, plain}, {shade_map ? depth_map : white, plain}}, 3);
    SDL_PushGPUFragmentUniformData(commands, 1, &block, sizeof block);
}
