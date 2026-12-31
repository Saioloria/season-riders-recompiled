#include "effects.h"
#include "effects_inner.h"

#include <math.h>
#include <string.h>

#include "effect_shaders.h"
#include "effects_puffs.h"
#include "effects_tracks.h"
#include "log.h"
#include "options.h"
#include "packs.h"
#include "quality.h"
#include "start.h"

#pragma code_seg(".r9$m")

#define LAMPS_FAR 60.0f
#define SPIRV_MAKER 2

typedef struct {
    float sun_space[SUN_PARTS][16], reach[4], to_sun[4], shadow[4], light[4], screen[4], lens[4], sky[4], earth[4], shown[4], above[4], track_place[4], eye[4], waves[4], lamps[LAMPS][4], lamp_look[4], mist[4], rain[4], roof[4];
} effect_block_t;

scene_view_t effects_scene = {.frame = 1};

static SDL_GPUDevice *gpu;
static SDL_GPUTexture *sun_map, *no_sun, *shade_map, *depth_map;
static SDL_GPUTexture *track_map;
static SDL_GPUSampler *compared, *plain, *around;
static int sun_width;
static bool possible, on;
static int shows_kinds;
static bool ground_is_old, finishes;
static lamp_t lamps[HALOS + 1];
static int lamp_count;
static int levels[SCENE_LOOKS];
static sun_t sun;
static effect_block_t block;

static const unsigned char *never_seen(const unsigned char *spirv, size_t size)
{
    uint32_t *copy = SDL_malloc(size);
    if (!copy)
        return spirv;
    memcpy(copy, spirv, size);
    copy[SPIRV_MAKER] ^= (uint32_t)SDL_GetPerformanceCounter() & 0xFFFF;
    return (const unsigned char *)copy;
}

SDL_GPUShader *effects_shader(SDL_GPUDevice *device, bool vertex, Uint32 samplers, Uint32 blocks, const unsigned char *spirv, size_t spirv_size, const unsigned char *dxbc, size_t dxbc_size, const unsigned char *msl, size_t msl_size)
{
    SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(device);
    SDL_GPUShaderCreateInfo info = {.stage = vertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT, .num_samplers = samplers, .num_uniform_buffers = blocks, .entrypoint = "main"};
    if (formats & SDL_GPU_SHADERFORMAT_SPIRV) {
        info.format = SDL_GPU_SHADERFORMAT_SPIRV;
        info.code = options.cold_shaders ? never_seen(spirv, spirv_size) : spirv;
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

static bool is_winter(void)
{
    return strstr(options.game, "winter") != NULL;
}

season_t effects_season(void)
{
    static const char *const games[] = {"autumn", "winter", "spring", "summer"};
    static int found = -1;
    for (int i = 0; found < 0 && i < 4; i++)
        found = strstr(options.game, games[i]) ? i : -1;
    return found < 0 ? SEASON_AUTUMN : (season_t)found;
}

static float ground_reach(void)
{
    float plants = is_winter() ? snowfield_reach((strength_t)levels[SCENE_SNOW]) : grass_reach((grass_t)levels[SCENE_GRASS]);
    return levels[SCENE_WATER] ? SDL_max(plants, 30.0f) : levels[SCENE_AIR] ? SDL_max(plants, 14.0f) : plants;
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
    if (!settings.try_effects)
        return false;
    gpu = device;
    shaders->vertex = SHADER(device, world_vert, true, 0, 2);
    shaders->pixel = SHADER(device, world_frag, false, EFFECT_SAMPLERS, 2);
    shaders->ground = SHADER(device, ground_frag, false, EFFECT_SAMPLERS, 2);
    shaders->above = SHADER(device, above_frag, false, EFFECT_SAMPLERS, 2);
    shaders->water = SHADER(device, water_frag, false, EFFECT_SAMPLERS, 2);
    no_sun = effects_map(gpu, deep, 1, 1, true);
    plain = SDL_CreateGPUSampler(gpu, &(SDL_GPUSamplerCreateInfo){.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE, .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE});
    compared = SDL_CreateGPUSampler(gpu, &(SDL_GPUSamplerCreateInfo){.min_filter = SDL_GPU_FILTER_LINEAR, .mag_filter = SDL_GPU_FILTER_LINEAR, .address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
                                     .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE, .compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL, .enable_compare = true});
    around = SDL_CreateGPUSampler(gpu, &(SDL_GPUSamplerCreateInfo){.min_filter = SDL_GPU_FILTER_LINEAR, .mag_filter = SDL_GPU_FILTER_LINEAR});
    possible = around && tracks_start(device) && shaders->vertex && shaders->pixel && shaders->ground && shaders->above && shaders->water && no_sun && plain && compared && things_start(device) && corners_start(device) && ground_start(device) && grass_start(device) && snowfield_start(device) && halo_start(device) && air_start(device) && puffs_start(device) && finish_start(device) &&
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

bool effects_ground_is_old(void)
{
    return ground_is_old;
}

bool effects_watch(void)
{
    return on || finishes;
}

bool effects_waves(void)
{
    return on && levels[SCENE_WATER];
}

bool effects_need_things(void)
{
    return on && (levels[SCENE_SHADOWS] || levels[SCENE_LIGHT] >= STRENGTH_HIGH || levels[SCENE_LAMPS] || levels[SCENE_AIR] || settings.rain || levels[SCENE_RAYS] || levels[SCENE_FOCUS] || effects_need_ground());
}

void effects_show_kinds(int what)
{
    shows_kinds = what;
}

bool effects_need_ground(void)
{
    return on && effects_scene.seen && ground_is_old;
}

int effects_sway(int kind, float *wind)
{
    int type = effects_scene.wind <= 0.0f ? 0 : kind == KIND_LEAF ? 1 : kind == KIND_BARK || kind == KIND_TRUNK ? 2 : kind == KIND_PLANT ? 3 : 0;
    wind[0] = effects_scene.seconds;
    wind[1] = effects_scene.wind;
    wind[2] = (float)type;
    wind[3] = 0.0f;
    return type;
}

bool effects_after_world(void)
{
    return finishes || (on && effects_scene.seen && (levels[SCENE_LAMPS] || levels[SCENE_AIR]));
}

void effects_in_air(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const surroundings_t *around, SDL_GPUTexture *white)
{
    if (!on || !effects_scene.seen)
        return;
    (void)white;
    if (lamp_count)
        halo_draw(commands, pass, lamps, SDL_min(lamp_count, HALOS), block.lamp_look[0], around);
    if (levels[SCENE_AIR]) {
        puffs_draw(commands, pass, (strength_t)levels[SCENE_AIR], around);
        air_draw(commands, pass, (strength_t)levels[SCENE_AIR], around);
    }
    if (settings.rain)
        rain_draw(commands, pass, (rain_t)settings.rain, around);
}

bool effects_finish_picture(void)
{
    return finishes;
}

void effects_finish(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *picture, const surroundings_t *around, UINT width, UINT height)
{
    const bool whole = on && effects_scene.seen;
    const finish_t wanted = {levels[SCENE_BLOOM], levels[SCENE_RAYS], levels[SCENE_VIGNETTE], levels[SCENE_FOCUS], settings.filter, settings.filter_strength, settings.rain, whole && (levels[SCENE_RAYS] || levels[SCENE_FOCUS]) ? depth_map : NULL};
    finish_prepare(commands, &wanted, picture, around->format, width, height);
}

void effects_finish_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const surroundings_t *around, SDL_GPUTexture *white)
{
    finish_draw(commands, pass, around, white);
}

void effects_make_ready(int part, const surroundings_t *around)
{
    static void (*const parts[EFFECT_PARTS])(const surroundings_t *around) = {NULL, halo_make_ready, air_make_ready, puffs_make_ready, finish_make_ready};
    if (!effects_possible())
        return;
    if (parts[part])
        parts[part](around);
    else
        is_winter() ? snowfield_make_ready(around) : grass_make_ready(around);
}

SDL_GPURenderPass *effects_begin_ground(SDL_GPUCommandBuffer *commands, D3DMATRIX *space)
{
    SDL_GPURenderPass *pass = ground_begin(commands, ground_reach(), space);
    return pass;
}

void effects_end_ground(SDL_GPUCommandBuffer *commands, SDL_GPUBuffer *nothing)
{
    things_on_ground(commands, &effects_ground, nothing);
}

void effects_on_ground(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const surroundings_t *around, SDL_GPUTexture *white)
{
    const sun_t *shown_sun = levels[SCENE_SHADOWS] && sun_map ? &sun : NULL;
    SDL_GPUTexture *from_sun = sun_map ? sun_map : no_sun, *trodden = track_map ? track_map : white;
    if (!effects_ground.depth || !(is_winter() ? levels[SCENE_SNOW] : levels[SCENE_GRASS]))
        return;
    if (is_winter())
        snowfield_draw(commands, pass, (strength_t)levels[SCENE_SNOW], around, shown_sun, from_sun, compared, trodden, block.track_place);
    else
        grass_draw(commands, pass, (grass_t)levels[SCENE_GRASS], around, shown_sun, from_sun, compared, trodden, block.track_place);
}

void effects_frame(void)
{
    int most = 0;
    memcpy(levels, quality_looks(), sizeof levels);
    for (int i = 0; i < SCENE_LOOKS; i++)
        most = SDL_max(most, levels[i]);
    bool now = effects_possible() && start_in_game() && ((most && quality_wants_looks()) || shows_kinds || settings.rain);
    if (!quality_wants_looks())
        memset(levels, 0, sizeof levels);
    finishes = effects_possible() && start_in_game() && (settings.filter || settings.rain || (now && (levels[SCENE_BLOOM] || levels[SCENE_RAYS] || levels[SCENE_VIGNETTE] || levels[SCENE_FOCUS])));
    if (now != on)
        log_line("effects: %s", now ? "on" : "off");
    on = now;
    things_frame(on);
    puffs_use(on && levels[SCENE_AIR]);
    tracks_use(on ? (tracks_t)levels[SCENE_TRACKS] : TRACKS_OFF);
    effects_scene.seen = effects_scene.prepared = false;
    effects_scene.frame++;
}

static void tint(float *color, const float *from, float brightness)
{
    float gray = from[0] * 0.3f + from[1] * 0.59f + from[2] * 0.11f;
    for (int i = 0; i < 3; i++)
        color[i] = gray > 0.0f ? brightness * (0.9f + 0.1f * from[i] / gray) : brightness;
}

static void find_mist(void)
{
    static const float dense[STRENGTHS] = {0.0f, 0.22f, 0.32f, 0.42f, 0.5f};
    static float height, strong;
    float now = 0.0f, *mist = effects_scene.mist;
    bool misty = levels[SCENE_AIR] && effects_season() <= SEASON_WINTER, found = misty && things_water(&now);
    if (found)
        height = strong < 0.01f || fabsf(now - height) > 12.0f ? now : height + (now - height) * 0.02f;
    strong += ((found ? 1.0f : 0.0f) - strong) * 0.02f;
    mist[0] = misty ? strong * dense[levels[SCENE_AIR]] : 0.0f;
    mist[1] = height;
    mist[2] = 2.6f;
    mist[3] = effects_scene.seconds;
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
    static const float swell[STRENGTHS] = {0.0f, 0.5f, 0.7f, 0.9f, 1.0f};
    memcpy(block.eye, effects_scene.eye, sizeof effects_scene.eye);
    block.waves[0] = effects_scene.seconds;
    block.waves[1] = swell[levels[SCENE_WATER]];
    block.shown[3] = effects_ground.height;
    static const float shine[STRENGTHS] = {0.0f, 0.55f, 0.75f, 0.9f, 1.0f};
    lamp_count = levels[SCENE_LAMPS] ? things_lamps(lamps, LAMPS_FAR) : 0;
    for (int i = 0; i < SDL_min(lamp_count, LAMPS); i++) {
        memcpy(block.lamps[i], lamps[i].place, sizeof lamps[i].place);
        block.lamps[i][3] = lamp_fade(lamps, lamp_count, i, LAMPS, LAMPS_FAR);
    }
    block.lamp_look[0] = shine[levels[SCENE_LAMPS]];
    block.lamp_look[1] = (float)SDL_min(lamp_count, LAMPS);
    static const float wetness[RAINS] = {0.0f, 0.55f, 0.8f, 1.0f};
    block.rain[0] = wetness[settings.rain];
    effects_scene.clear = 1.0f - 0.72f * wetness[settings.rain];
    if (shadows)
        block.to_sun[3] = effects_scene.clear;
    find_mist();
    memcpy(block.mist, effects_scene.mist, sizeof block.mist);
    block.shown[0] = (float)shows_kinds;
    block.shown[1] = is_winter() ? 1.0f : 0.0f;
    block.shown[2] = is_winter() && levels[SCENE_SNOW] ? 1.0f : 0.0f;
    block.above[0] = effects_ground.middle[0];
    block.above[1] = effects_ground.middle[1];
    block.above[2] = effects_ground.reach > 0.0f ? 0.5f / effects_ground.reach : 0.0f;
}

bool effects_seen(const D3DMATRIX *view, const D3DMATRIX *projection)
{
    const scene_view_t *scene = &effects_scene;
    return scene->seen && !memcmp(&scene->view, view, sizeof *view) && !memcmp(&scene->projection, projection, sizeof *projection);
}

bool effects_view(const D3DMATRIX *view, const D3DMATRIX *projection, const D3DVECTOR *light, const float *sky, UINT width, UINT height)
{
    scene_view_t *scene = &effects_scene;
    if (scene->seen)
        return effects_seen(view, projection);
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
    static const float breeze[STRENGTHS] = {0.0f, 0.5f, 0.75f, 1.0f, 1.25f};
    scene->seconds = ground_seconds();
    scene->wind = breeze[levels[SCENE_WIND]];
    sun_find(light);
    ground_is_old = shows_kinds > 1 || (ground_reach() > 0.0f && ground_needs_drawing(ground_reach()));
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
    if (!shade_map && (levels[SCENE_RAYS] || levels[SCENE_FOCUS]))
        depth_map = corners_depth(commands, nothing);
    block.light[2] = shade_map ? 1.0f : 0.0f;
    if (levels[SCENE_AIR] || settings.rain)
        air_prepare(commands, nothing);
    const roof_map_t *roof = settings.rain ? air_roof() : NULL;
    if (roof) {
        block.roof[0] = roof->middle[0];
        block.roof[1] = roof->middle[1];
        block.roof[2] = 0.5f / roof->reach;
        block.roof[3] = roof->height;
    }
    track_map = tracks_wanted() ? tracks_map(commands, block.track_place) : NULL;
    things_drawn();
    effects_scene.prepared = true;
}

void effects_bind(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, SDL_GPUTexture *white)
{
    if (!on || !effects_scene.seen)
        return;
    const roof_map_t *roof = air_roof();
    SDL_BindGPUFragmentSamplers(pass, 8, (SDL_GPUTextureSamplerBinding[]){{sun_map ? sun_map : no_sun, compared}, {shade_map ? shade_map : white, plain}, {shade_map ? depth_map : white, plain}, {effects_ground.surface ? effects_ground.surface : white, plain}, {track_map ? track_map : white, around}, {effects_ground.depth ? effects_ground.depth : white, plain}, {roof ? roof->depth : white, plain}}, 7);
    SDL_PushGPUFragmentUniformData(commands, 1, &block, sizeof block);
}
