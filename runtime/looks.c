#include "looks.h"
#include "looks_inner.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "log.h"
#include "look_shaders.h"
#include "options.h"
#include "packs.h"
#include "quality.h"
#include "settings.h"
#include "snow.h"
#include "start.h"

#pragma code_seg(".r9$m")

#define PARTS 3
#define PART_SIZE 2048
#define KNOWN 6144
#define HEADS 4096
#define PIPELINES 64
#define STEADY 4
#define FURTHEST 260.0f
#define LOWEST_SUN 0.42f
#define NONE (-1)
#define ROOF_SIZE 1024
#define ROOF_REACH 64.0f
#define ROOF_DEEP 120.0f
#define ROOF_FRAMES 30
#define SMALLEST 0.7f
#define LAMPS 8
#define GROUND_SIZE 768
#define GROUND_REACH 35.0f
#define LAMP_FAR 46.0f
#define NEAR_GROUND -0.1f / (2.0f * ROOF_DEEP), 0.6f / (2.0f * ROOF_DEEP)
#define SPOTS 64
#define CROWN_FAR 45.0f
#define CROWN_LEAST 2.2f
#define SWAMP_FAR 60.0f
#define SWAMP_TREES 3.0f
#define NO_WATER -1e9f
#define WISPS 13.0f
#define GLASS_WIDE 0.36f
#define GLASS_HIGH 0.32f

typedef enum { MAP_VIEW, MAP_SUN, MAP_BARE } map_t;

typedef struct {
    D3DMATRIX to_clip, world, space;
    float wind[4];
} caster_block_t;

typedef struct {
    D3DMATRIX space;
    float spots[SPOTS][4];
} spots_block_t;

typedef struct {
    caster_t caster;
    uint32_t hash;
    int next, age;
    unsigned seen, measured;
    float middle[3], radius, lamp[3];
    bool done, shines;
} known_t;

typedef struct {
    float sun_space[PARTS][16], texels[4], to_sun[4], strength[4], screen[4], lens[4], sky[4], earth[4], season[4], track_place[4], eye[4];
    D3DMATRIX roof_space;
    float lamps[LAMPS][4], lamp_look[4], detail[4];
} look_block_t;

typedef struct {
    float lens[4], size[4], to_sun[4];
} trace_block_t;

typedef struct {
    uint32_t key;
    SDL_GPUGraphicsPipeline *pipeline;
} caster_pipeline_t;

static const float radii[PARTS] = {11.0f, 38.0f, 130.0f};

static SDL_GPUDevice *gpu;
static SDL_GPUShader *caster_vertex, *caster_pixel, *bare_pixel, *spot_vertex, *spot_pixel, *whole_vertex, *trace_pixel, *smooth_pixel;
static SDL_GPUGraphicsPipeline *trace_pipeline, *smooth_pipeline, *spot_pipeline;
static const SDL_GPUColorTargetDescription bare_target = {.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
    .blend_state = {SDL_GPU_BLENDFACTOR_SRC_ALPHA, SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_GPU_BLENDOP_ADD, SDL_GPU_BLENDFACTOR_SRC_ALPHA, SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_GPU_BLENDOP_ADD, .enable_blend = true}};
static D3DMATRIX ground_space;
static caster_pipeline_t pipelines[PIPELINES];
static int pipeline_count;
static SDL_GPUTexture *ground_color, *ground_kind, *ground_depth, *patterns, *roof_map, *sun_map, *depth_map, *traced_map, *shade_map;
static UINT map_width, map_height;
static SDL_GPUSampler *compared, *plain, *soft, *around, *around_sharp;
static known_t known[KNOWN];
static int heads[HEADS], known_count;
static caster_t loose[KNOWN];
static int loose_count;
static unsigned frame = 1;
static bool possible, on, viewed, started;
static float ground_middle[2], amount[SCENE_LOOKS], roof_middle[3];
static unsigned roof_drawn;
static bool shows_kinds;
static season_kind_t season;
static D3DMATRIX view, projection, to_clip;
static float eye[3], to_sun[3], sun_shown[3], fog_shown[3], water_level = NO_WATER, swamp;
static crowns_t crowns;
static look_block_t block;

bool looks_possible(void)
{
    return possible && !options.original;
}

bool looks_on(void)
{
    return on;
}

static season_kind_t season_of_game(void)
{
    static const char *const names[] = {NULL, "autumn", "winter", "spring", "summer"};
    for (int i = SEASON_AUTUMN; i <= SEASON_SUMMER; i++)
        if (strstr(options.game, names[i]))
            return (season_kind_t)i;
    return SEASON_NONE;
}

static bool is_seasonal(void)
{
    return on && season != SEASON_NONE && amount[SCENE_SEASON] > 0.0f;
}

static bool is_snowy(void)
{
    return is_seasonal() && season == SEASON_WINTER;
}

void looks_show_kinds(bool show)
{
    shows_kinds = show;
}

bool looks_waves(void)
{
    return on && amount[SCENE_WATER] > 0.0f;
}

int looks_sway(int kind, float *wind)
{
    int type = !on || amount[SCENE_TREES] <= 0.0f ? 0 : kind == KIND_LEAF ? 1 : kind == KIND_BARK || kind == KIND_TRUNK ? 2 : 0;
    wind[0] = block.season[2];
    wind[1] = amount[SCENE_TREES];
    wind[2] = (float)type;
    wind[3] = 0.0f;
    return type;
}

static bool grows(void)
{
    return on && viewed && season != SEASON_WINTER && amount[SCENE_GRASS] > 0.0f;
}

bool looks_charts(void)
{
    return grows() || (viewed && is_seasonal() && season != SEASON_WINTER);
}

void looks_water(float level)
{
    water_level = level;
}

bool looks_tracks(void)
{
    return is_seasonal() || (on && season != SEASON_WINTER && amount[SCENE_GRASS] > 0.0f);
}

int looks_sole(void)
{
    return season == SEASON_WINTER ? 3 : 7;
}

static bool needs_depth(void)
{
    return amount[SCENE_TRACED] > 0.0f || amount[SCENE_GLOW] > 0.0f || amount[SCENE_WATER] > 0.0f || is_seasonal();
}

bool looks_shadows(void)
{
    return on && amount[SCENE_SHADOWS] > 0.0f;
}

SDL_GPUShader *looks_shader(bool vertex, Uint32 samplers, Uint32 blocks, const unsigned char *spirv, size_t spirv_size, const unsigned char *dxbc, size_t dxbc_size, const unsigned char *msl, size_t msl_size)
{
    SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(gpu);
    SDL_GPUShaderCreateInfo info = {.stage = vertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT, .num_samplers = samplers, .num_uniform_buffers = blocks, .entrypoint = "main"};
    if (formats & SDL_GPU_SHADERFORMAT_SPIRV) {
        info.format = SDL_GPU_SHADERFORMAT_SPIRV;
        info.code = spirv;
        info.code_size = spirv_size;
    } else if (formats & SDL_GPU_SHADERFORMAT_DXBC) {
        if (dxbc_size < 16)
            return NULL;
        info.format = SDL_GPU_SHADERFORMAT_DXBC;
        info.code = dxbc;
        info.code_size = dxbc_size;
    } else {
        info.format = SDL_GPU_SHADERFORMAT_MSL;
        info.code = msl;
        info.code_size = msl_size;
        info.entrypoint = "main0";
    }
    return SDL_CreateGPUShader(gpu, &info);
}

SDL_GPUTexture *looks_map(SDL_GPUTextureFormat format, UINT width, UINT height, bool depth)
{
    return SDL_CreateGPUTexture(gpu, &(SDL_GPUTextureCreateInfo){.type = SDL_GPU_TEXTURETYPE_2D, .format = format, .width = width, .height = height, .layer_count_or_depth = 1, .num_levels = 1,
                                .usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | (depth ? SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET : SDL_GPU_TEXTUREUSAGE_COLOR_TARGET)});
}

static SDL_GPUGraphicsPipeline *whole_pipeline(SDL_GPUShader *pixel)
{
    return SDL_CreateGPUGraphicsPipeline(gpu, &(SDL_GPUGraphicsPipelineCreateInfo){.vertex_shader = whole_vertex, .fragment_shader = pixel, .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
                                         .target_info = {.color_target_descriptions = &(SDL_GPUColorTargetDescription){.format = SDL_GPU_TEXTUREFORMAT_R8G8_UNORM}, .num_color_targets = 1}});
}

bool looks_start(SDL_GPUDevice *device, SDL_GPUShader **vertex, SDL_GPUShader **pixel, SDL_GPUShader **map, SDL_GPUShader **water, SDL_GPUShader **earth)
{
    const SDL_GPUTextureFormat deep = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
    gpu = device;
    memset(heads, 0xFF, sizeof heads);
    *vertex = SHADER(look_vert, true, 0, 2);
    *pixel = SHADER(look_frag, false, LOOK_SAMPLERS, 2);
    *map = SHADER(map_frag, false, LOOK_SAMPLERS, 2);
    *water = SHADER(water_frag, false, LOOK_SAMPLERS, 2);
    *earth = SHADER(earth_frag, false, LOOK_SAMPLERS, 2);
    caster_vertex = SHADER(caster_vert, true, 0, 1);
    caster_pixel = SHADER(caster_frag, false, 1, 1);
    bare_pixel = SHADER(bare_frag, false, 2, 1);
    spot_vertex = SHADER(spot_vert, true, 0, 1);
    spot_pixel = SHADER(spot_frag, false, 1, 1);
    whole_vertex = SHADER(whole_vert, true, 0, 0);
    trace_pixel = SHADER(trace_frag, false, 1, 1);
    smooth_pixel = SHADER(smooth_frag, false, 2, 1);
    if (*vertex && *pixel && *map && *water && *earth && bare_pixel && spot_vertex && spot_pixel && caster_vertex && caster_pixel && whole_vertex && trace_pixel && smooth_pixel &&
        SDL_GPUTextureSupportsFormat(gpu, deep, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER)) {
        trace_pipeline = whole_pipeline(trace_pixel);
        spot_pipeline = SDL_CreateGPUGraphicsPipeline(gpu, &(SDL_GPUGraphicsPipelineCreateInfo){.vertex_shader = spot_vertex, .fragment_shader = spot_pixel, .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP,
                                                      .target_info = {.color_target_descriptions = &bare_target, .num_color_targets = 1}});
        smooth_pipeline = whole_pipeline(smooth_pixel);
        plain = SDL_CreateGPUSampler(gpu, &(SDL_GPUSamplerCreateInfo){.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE, .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE});
        soft = SDL_CreateGPUSampler(gpu, &(SDL_GPUSamplerCreateInfo){.min_filter = SDL_GPU_FILTER_LINEAR, .mag_filter = SDL_GPU_FILTER_LINEAR, .address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
                                     .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE});
        around = SDL_CreateGPUSampler(gpu, &(SDL_GPUSamplerCreateInfo){.min_filter = SDL_GPU_FILTER_LINEAR, .mag_filter = SDL_GPU_FILTER_LINEAR});
        around_sharp = SDL_CreateGPUSampler(gpu, &(SDL_GPUSamplerCreateInfo){.min_filter = SDL_GPU_FILTER_LINEAR, .mag_filter = SDL_GPU_FILTER_LINEAR, .mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR, .max_anisotropy = 4.0f, .enable_anisotropy = true, .max_lod = 1000.0f});
        compared = SDL_CreateGPUSampler(gpu, &(SDL_GPUSamplerCreateInfo){.min_filter = SDL_GPU_FILTER_LINEAR, .mag_filter = SDL_GPU_FILTER_LINEAR, .address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
                                         .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE, .compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL, .enable_compare = true});
        possible = trace_pipeline && spot_pipeline && smooth_pipeline && plain && soft && around && around_sharp && compared && finish_start(gpu, whole_vertex) && air_start(gpu) && season_start(gpu, whole_vertex) && grass_start(gpu);
    }
    if (!possible)
        log_line("looks: not possible here: %s", SDL_GetError());
    return possible;
}

static float dot(const float *a, const float *b)
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static D3DMATRIX times(const D3DMATRIX *a, const D3DMATRIX *b)
{
    D3DMATRIX result;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            result.m[i][j] = a->m[i][0] * b->m[0][j] + a->m[i][1] * b->m[1][j] + a->m[i][2] * b->m[2][j] + a->m[i][3] * b->m[3][j];
    return result;
}

static void find_sun(const D3DVECTOR *light)
{
    float way[3] = {-light->x, -light->y, -light->z}, length = sqrtf(dot(way, way)), flat = sqrtf(way[0] * way[0] + way[2] * way[2]);
    if (length <= 0.0f || way[1] <= 0.0f) {
        to_sun[0] = to_sun[2] = 0.0f;
        to_sun[1] = 1.0f;
        memcpy(sun_shown, to_sun, sizeof sun_shown);
        return;
    }
    for (int i = 0; i < 3; i++)
        to_sun[i] = sun_shown[i] = way[i] / length;
    if (to_sun[1] < LOWEST_SUN && flat > 0.0f) {
        float wide = sqrtf(1.0f - LOWEST_SUN * LOWEST_SUN) / flat;
        to_sun[0] = way[0] * wide;
        to_sun[1] = LOWEST_SUN;
        to_sun[2] = way[2] * wide;
    }
}

static void aim(int part)
{
    float right[3] = {to_sun[2], 0.0f, -to_sun[0]}, length = sqrtf(dot(right, right)), ahead[3] = {view.m[0][2], 0.0f, view.m[2][2]}, forward = sqrtf(dot(ahead, ahead)), middle[3];
    if (length < 0.001f) {
        right[0] = length = 1.0f;
        right[2] = 0.0f;
    }
    for (int i = 0; i < 3; i++) {
        right[i] /= length;
        middle[i] = eye[i] + (forward > 0.0f ? ahead[i] / forward : 0.0f) * radii[part] * 0.7f;
    }
    const float up[3] = {to_sun[1] * right[2] - to_sun[2] * right[1], to_sun[2] * right[0] - to_sun[0] * right[2], to_sun[0] * right[1] - to_sun[1] * right[0]};
    float texel = 2.0f * radii[part] / PART_SIZE, across = floorf(dot(middle, right) / texel) * texel, along = floorf(dot(middle, up) / texel) * texel, deep = radii[part] * 2.0f + 250.0f;
    D3DMATRIX *m = (D3DMATRIX *)block.sun_space[part];
    memset(m, 0, sizeof *m);
    for (int i = 0; i < 3; i++) {
        m->m[i][0] = right[i] / radii[part];
        m->m[i][1] = up[i] / radii[part];
        m->m[i][2] = -to_sun[i] / (2.0f * deep);
    }
    m->m[3][0] = -across / radii[part];
    m->m[3][1] = -along / radii[part];
    m->m[3][2] = dot(middle, to_sun) / (2.0f * deep) + 0.5f;
    m->m[3][3] = 1.0f;
    block.texels[part] = texel;
}

static void tint(float *color, const float *from, float brightness)
{
    float gray = from[0] * 0.3f + from[1] * 0.59f + from[2] * 0.11f;
    for (int i = 0; i < 3; i++)
        color[i] = brightness * (gray > 0.0f ? 0.5f + 0.5f * from[i] / gray : 1.0f);
}

static void choose_lamps(void)
{
    float nearest[LAMPS + 1][4];
    int count = 0;
    for (int i = 0; i < known_count; i++) {
        const known_t *entry = &known[i];
        float way[3] = {entry->lamp[0] - eye[0], entry->lamp[1] - eye[1], entry->lamp[2] - eye[2]}, away = sqrtf(dot(way, way));
        if (!entry->shines || !entry->caster.vertices || away > LAMP_FAR)
            continue;
        int at = SDL_min(count, LAMPS);
        for (; at > 0 && nearest[at - 1][3] > away; at--)
            memcpy(nearest[at], nearest[at - 1], sizeof nearest[at]);
        if (at > LAMPS)
            continue;
        memcpy(nearest[at], entry->lamp, sizeof entry->lamp);
        nearest[at][3] = away;
        count = SDL_min(count + 1, LAMPS + 1);
    }
    float last = count > LAMPS ? nearest[LAMPS][3] : LAMP_FAR;
    memset(block.lamps, 0, sizeof block.lamps);
    for (int i = 0; i < SDL_min(count, LAMPS); i++) {
        memcpy(block.lamps[i], nearest[i], 3 * sizeof(float));
        block.lamps[i][3] = SDL_clamp((last - nearest[i][3]) / (last * 0.2f), 0.0f, 1.0f);
    }
    block.detail[0] = amount[SCENE_DETAIL];
    block.detail[1] = amount[SCENE_TREES];
    block.detail[2] = amount[SCENE_WATER];
    block.lamp_look[0] = amount[SCENE_LAMPS];
    block.lamp_look[1] = (float)SDL_min(count, LAMPS);
    block.lamp_look[2] = shows_kinds ? 1.0f : 0.0f;
}

static void choose_crowns(void)
{
    const known_t *nearest[CROWNS + 1];
    float ways[CROWNS + 1];
    int count = 0;
    for (int i = 0; i < known_count; i++) {
        const known_t *entry = &known[i];
        const float *tint = entry->caster.tint;
        float x = entry->middle[0] - eye[0], z = entry->middle[2] - eye[2], away = sqrtf(x * x + z * z);
        if (!tint || !entry->caster.vertices || !entry->measured || entry->radius < CROWN_LEAST || away > CROWN_FAR || tint[1] > tint[0] * 1.02f)
            continue;
        int at = SDL_min(count, CROWNS);
        for (; at > 0 && ways[at - 1] > away; at--) {
            nearest[at] = nearest[at - 1];
            ways[at] = ways[at - 1];
        }
        nearest[at] = entry;
        ways[at] = away;
        count = SDL_min(count + 1, CROWNS + 1);
    }
    float last = count > CROWNS ? ways[CROWNS] : CROWN_FAR;
    crowns.count = SDL_min(count, CROWNS);
    for (int i = 0; i < crowns.count; i++) {
        memcpy(crowns.places[i], nearest[i]->middle, 3 * sizeof(float));
        crowns.places[i][3] = nearest[i]->radius;
        memcpy(crowns.colors[i], nearest[i]->caster.tint, 3 * sizeof(float));
        crowns.colors[i][3] = SDL_clamp((last - ways[i]) / (last * 0.2f), 0.0f, 1.0f);
    }
}

static void find_swamp(float seconds)
{
    float trees = 0.0f;
    for (int i = 0; i < known_count; i++) {
        float x = known[i].middle[0] - eye[0], z = known[i].middle[2] - eye[2];
        if (known[i].caster.kind == KIND_SWAMP && known[i].measured && x * x + z * z < SWAMP_FAR * SWAMP_FAR)
            trees += 1.0f;
    }
    float wanted = SDL_min(trees / SWAMP_TREES, 1.0f), step = seconds * 0.35f;
    swamp += SDL_clamp(wanted - swamp, -step, step);
}

static void add_wisps(float seconds)
{
    static float owed;
    owed = SDL_min(owed + seconds * WISPS * amount[SCENE_SEASON], 3.0f);
    for (; owed >= 1.0f; owed -= 1.0f) {
        float turn = season_chance() * 6.2832f, away = 5.0f + 19.0f * sqrtf(season_chance());
        float place[3] = {eye[0] + cosf(turn) * away, 0.0f, eye[2] + sinf(turn) * away};
        if (!snow_height(place[0], place[2], &place[1]))
            continue;
        place[1] += 0.12f;
        puffs_wisp(place);
    }
}

static void move_season(void)
{
    static float last;
    float seconds = SDL_clamp(block.season[2] - last, 0.0f, 0.1f);
    last = block.season[2];
    puffs_move(seconds);
    crowns.count = 0;
    if (!is_seasonal())
        return;
    if (season == SEASON_AUTUMN)
        choose_crowns();
    if (season == SEASON_SUMMER)
        find_swamp(seconds);
    if (season == SEASON_WINTER)
        add_wisps(seconds);
}

void looks_hoof(const float *place, const float *way, float seconds)
{
    const float *leaf = NULL;
    if (!is_seasonal() || (season != SEASON_WINTER && place[1] < water_level + 0.15f))
        return;
    for (int i = 0; i < crowns.count && !leaf; i++) {
        float x = place[0] - crowns.places[i][0], z = place[2] - crowns.places[i][2], reach = crowns.places[i][3] * 0.85f;
        leaf = x * x + z * z < reach * reach ? crowns.colors[i] : NULL;
    }
    puffs_hoof(place, way, seconds * (0.4f + 0.6f * amount[SCENE_SEASON]), season == SEASON_WINTER ? HOOF_SNOW : HOOF_EARTH, leaf);
}

bool looks_breathes(void)
{
    return is_snowy();
}

void looks_breath(const float *mouth, const float *ahead, const float *way, float wide)
{
    puffs_breath(mouth, ahead, way, wide);
}

bool looks_view(const D3DMATRIX *now, const D3DMATRIX *lens, const D3DVECTOR *light, const float *sky, UINT width, UINT height)
{
    static const float earth[3] = {0.55f, 0.50f, 0.40f};
    if (viewed)
        return !memcmp(&view, now, sizeof view) && !memcmp(&projection, lens, sizeof projection);
    viewed = true;
    view = *now;
    projection = *lens;
    to_clip = times(&view, &projection);
    for (int i = 0; i < 4; i++) {
        to_clip.m[i][0] += to_clip.m[i][3] / (float)width;
        to_clip.m[i][1] -= to_clip.m[i][3] / (float)height;
    }
    for (int i = 0; i < 3; i++)
        eye[i] = -(view.m[3][0] * view.m[i][0] + view.m[3][1] * view.m[i][1] + view.m[3][2] * view.m[i][2]);
    find_sun(light);
    for (int i = 0; i < PARTS; i++)
        aim(i);
    memcpy(block.to_sun, to_sun, sizeof to_sun);
    block.texels[3] = 1.0f / PART_SIZE;
    tint(block.sky, sky, 1.04f);
    tint(block.earth, earth, 0.82f);
    block.strength[0] = amount[SCENE_SHADOWS];
    block.strength[1] = amount[SCENE_TRACED];
    block.strength[2] = amount[SCENE_LIGHT];
    block.season[0] = (float)season;
    block.season[1] = amount[SCENE_SEASON];
    block.season[2] = air_seconds();
    block.season[3] = water_level;
    memcpy(fog_shown, sky, sizeof fog_shown);
    move_season();
    snow_middle(&block.track_place[0], &block.track_place[1]);
    block.track_place[2] = SNOW_SIZE;
    memcpy(block.eye, eye, sizeof eye);
    choose_lamps();
    block.screen[0] = 1.0f / (float)width;
    block.screen[1] = 1.0f / (float)height;
    block.lens[0] = projection.m[3][2];
    block.lens[1] = projection.m[2][2];
    block.lens[2] = projection.m[0][0];
    block.lens[3] = projection.m[1][1];
    UINT half_width = SDL_max(width / 2, 1), half_height = SDL_max(height / 2, 1);
    if (!patterns)
        patterns = detail_patterns(gpu);
    if (!roof_map)
        roof_map = looks_map(SDL_GPU_TEXTUREFORMAT_D32_FLOAT, ROOF_SIZE, ROOF_SIZE, true);
    if (!sun_map)
        sun_map = looks_map(SDL_GPU_TEXTUREFORMAT_D32_FLOAT, PART_SIZE * PARTS, PART_SIZE, true);
    if (half_width != map_width || half_height != map_height) {
        SDL_GPUTexture **const maps[] = {&depth_map, &traced_map, &shade_map};
        for (int i = 0; i < 3; i++) {
            if (*maps[i])
                SDL_ReleaseGPUTexture(gpu, *maps[i]);
            *maps[i] = looks_map(i ? SDL_GPU_TEXTUREFORMAT_R8G8_UNORM : SDL_GPU_TEXTUREFORMAT_D32_FLOAT, half_width, half_height, !i);
        }
        map_width = half_width;
        map_height = half_height;
    }
    if (!patterns || !roof_map || !sun_map || !depth_map || !traced_map || !shade_map) {
        log_line("looks: no room for the maps: %s", SDL_GetError());
        possible = on = false;
    }
    return on;
}

static uint32_t hash_of(const caster_t *c)
{
    uint32_t parts[8] = {(uint32_t)(uintptr_t)c->vertices, (uint32_t)(uintptr_t)c->indices, c->vertex_offset, c->first, (uint32_t)c->base, c->count};
    memcpy(&parts[6], &c->world.m[3][0], 4);
    memcpy(&parts[7], &c->world.m[3][2], 4);
    return SDL_crc32(0, parts, sizeof parts);
}

static bool is_same(const caster_t *a, const caster_t *b)
{
    return a->vertices == b->vertices && a->indices == b->indices && a->vertex_offset == b->vertex_offset && a->first == b->first && a->base == b->base && a->count == b->count &&
           !memcmp(&a->world, &b->world, sizeof a->world);
}

static void find_lamp(known_t *entry)
{
    const caster_t *c = &entry->caster;
    size_t set = 12 + (c->format & D3DFVF_NORMAL ? 12 : 0) + (c->format & D3DFVF_DIFFUSE ? 4 : 0);
    float sum[3] = {0};
    int count = 0;
    for (uint32_t i = 0; i < c->count && c->format & D3DFVF_TEXCOUNT_MASK; i++) {
        const uint8_t *corner = c->points + (size_t)((c->numbers ? (int32_t)c->numbers[c->first + i] + c->base : (int32_t)(c->first + i))) * c->stride;
        const float *point = (const float *)corner, *at = (const float *)(corner + set);
        float x = at[0] - floorf(at[0]), y = at[1] - floorf(at[1]);
        if (x > GLASS_WIDE || y > GLASS_HIGH)
            continue;
        for (int k = 0; k < 3; k++)
            sum[k] += c->world.m[3][k] + point[0] * c->world.m[0][k] + point[1] * c->world.m[1][k] + point[2] * c->world.m[2][k];
        count++;
    }
    entry->shines = count > 0;
    for (int k = 0; k < 3 && count; k++)
        entry->lamp[k] = sum[k] / (float)count;
    if (options.seconds)
        log_line("looks: a lamp at %.1f %.1f %.1f, %d of %u corners are glass, radius %.1f", entry->lamp[0], entry->lamp[1], entry->lamp[2], count, (unsigned)c->count, entry->radius);
}

static void measure(known_t *entry)
{
    const caster_t *c = &entry->caster;
    float low[3] = {1e9f, 1e9f, 1e9f}, high[3] = {-1e9f, -1e9f, -1e9f}, size = 0.0f, largest = 0.0f;
    for (uint32_t i = 0; i < c->count; i++) {
        const float *point = (const float *)(c->points + (size_t)((c->numbers ? (int32_t)c->numbers[c->first + i] + c->base : (int32_t)(c->first + i))) * c->stride);
        for (int k = 0; k < 3; k++) {
            low[k] = SDL_min(low[k], point[k]);
            high[k] = SDL_max(high[k], point[k]);
        }
    }
    for (int k = 0; k < 3; k++) {
        const float *row = c->world.m[k];
        entry->middle[k] = c->world.m[3][k] + (low[0] + high[0]) / 2.0f * c->world.m[0][k] + (low[1] + high[1]) / 2.0f * c->world.m[1][k] + (low[2] + high[2]) / 2.0f * c->world.m[2][k];
        size += (high[k] - low[k]) * (high[k] - low[k]);
        largest = SDL_max(largest, dot(row, row));
    }
    entry->radius = sqrtf(size * largest) / 2.0f;
    entry->measured = 1;
    if (c->kind == KIND_LAMP)
        find_lamp(entry);
    if (options.seconds && (c->kind == KIND_ITEM || c->kind == KIND_COURSE))
        log_line("looks: %s at %.1f %.1f %.1f, radius %.1f", c->kind == KIND_ITEM ? "an item" : "a part of a course", entry->middle[0], entry->middle[1], entry->middle[2], entry->radius);
}

static known_t *find_known(const caster_t *caster, uint32_t hash)
{
    for (int i = heads[hash % HEADS]; i != NONE; i = known[i].next)
        if (known[i].hash == hash && known[i].caster.vertices && is_same(&known[i].caster, caster))
            return &known[i];
    return NULL;
}

void looks_crown(const caster_t *caster, float *crown)
{
    memset(crown, 0, 4 * sizeof(float));
    if (!on || amount[SCENE_TREES] <= 0.0f || caster->kind != KIND_LEAF || !caster->fixed || !caster->points)
        return;
    known_t *entry = find_known(caster, hash_of(caster)), fresh = {.caster = *caster};
    entry = entry ? entry : &fresh;
    if (!entry->measured)
        measure(entry);
    memcpy(crown, entry->middle, sizeof entry->middle);
    crown[3] = entry->radius;
}

float looks_cover(const caster_t *caster)
{
    if (!is_snowy() || !caster->fixed || caster->ground || snow_is_figure(caster->points))
        return 0.0f;
    known_t *entry = find_known(caster, hash_of(caster));
    if (!entry || entry->age < 2)
        return 0.0f;
    if (!entry->measured)
        measure(entry);
    return entry->radius > SMALLEST ? 1.0f : 0.0f;
}

void looks_add(const caster_t *caster)
{
    if (!on || !viewed)
        return;
    if (caster->fixed) {
        uint32_t hash = hash_of(caster);
        known_t *entry = find_known(caster, hash);
        if (entry) {
            if (entry->seen != frame) {
                entry->age++;
                entry->done = false;
            }
            entry->seen = frame;
            entry->caster = *caster;
            return;
        }
        if (known_count < KNOWN) {
            known[known_count] = (known_t){.caster = *caster, .hash = hash, .next = heads[hash % HEADS], .age = 1, .seen = frame};
            heads[hash % HEADS] = known_count++;
            return;
        }
    }
    if (loose_count < KNOWN)
        loose[loose_count++] = *caster;
}

static bool is_whole_in_view(const known_t *entry)
{
    const float *p = entry->middle, r = entry->radius;
    float at[3];
    for (int i = 0; i < 3; i++)
        at[i] = p[0] * view.m[0][i] + p[1] * view.m[1][i] + p[2] * view.m[2][i] + view.m[3][i];
    float wide = projection.m[0][0], high = projection.m[1][1];
    return at[2] > r + 1.0f && fabsf(at[0]) * wide + r * sqrtf(1.0f + wide * wide) < at[2] && fabsf(at[1]) * high + r * sqrtf(1.0f + high * high) < at[2];
}

static bool is_kept(known_t *entry)
{
    if (!entry->caster.vertices)
        return false;
    if (entry->age >= STEADY && !entry->measured)
        measure(entry);
    if (entry->seen == frame || !viewed)
        return true;
    float way[3] = {entry->middle[0] - eye[0], entry->middle[1] - eye[1], entry->middle[2] - eye[2]};
    return entry->age >= STEADY && sqrtf(dot(way, way)) - entry->radius < FURTHEST && !is_whole_in_view(entry);
}

void looks_frame(void)
{
    int kept = 0;
    memset(heads, 0xFF, sizeof heads);
    float most = 0.0f;
    const int *wanted = quality_looks();
    season = season_of_game();
    for (int i = 0; i < SCENE_LOOKS; i++) {
        amount[i] = (float)SDL_clamp(wanted[i], 0, SETTING_STEPS) / SETTING_STEPS;
        most = SDL_max(most, amount[i]);
    }
    bool now = looks_possible() && start_in_game() && ((most > 0.0f && quality_wants_looks()) || shows_kinds);
    for (int i = 0; now && i < known_count; i++) {
        if (!is_kept(&known[i]))
            continue;
        known[kept] = known[i];
        known[kept].next = heads[known[kept].hash % HEADS];
        heads[known[kept].hash % HEADS] = kept;
        kept++;
    }
    known_count = kept;
    loose_count = 0;
    if (!now)
        puffs_forget();
    on = now;
    viewed = started = false;
    frame++;
}

void looks_changed(const SDL_GPUBuffer *buffer)
{
    for (int i = 0; i < known_count; i++)
        if (known[i].caster.vertices == buffer || known[i].caster.indices == buffer)
            known[i].caster.vertices = NULL;
}

void looks_forget(const SDL_GPUTexture *texture)
{
    for (int i = 0; i < known_count; i++)
        if (known[i].caster.picture.texture == texture)
            known[i].caster.vertices = NULL;
}

static SDL_GPUGraphicsPipeline *caster_pipeline(const caster_t *c, map_t map)
{
    SDL_GPUCullMode cull = map != MAP_VIEW ? SDL_GPU_CULLMODE_NONE : c->cull;
    uint32_t set = 12 + (c->format & D3DFVF_NORMAL ? 12 : 0) + (c->format & D3DFVF_DIFFUSE ? 4 : 0), key = c->stride | set << 8 | (uint32_t)c->strip << 16 | (uint32_t)cull << 17 | (uint32_t)map << 20;
    bool has_set = (c->format & D3DFVF_TEXCOUNT_MASK) != 0;
    key |= (uint32_t)has_set << 21;
    for (int i = 0; i < pipeline_count; i++)
        if (pipelines[i].key == key)
            return pipelines[i].pipeline;
    if (pipeline_count == PIPELINES)
        return NULL;
    const SDL_GPUVertexBufferDescription buffers[] = {{0, c->stride, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0}, {1, 16, SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0}};
    const SDL_GPUVertexAttribute places[] = {{0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 0}, {3, has_set ? 0u : 1u, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, has_set ? set : 0}};
    SDL_GPUGraphicsPipelineTargetInfo target = {.depth_stencil_format = SDL_GPU_TEXTUREFORMAT_D32_FLOAT, .has_depth_stencil_target = true};
    if (map == MAP_BARE)
        target = (SDL_GPUGraphicsPipelineTargetInfo){.color_target_descriptions = &bare_target, .num_color_targets = 1};
    SDL_GPUGraphicsPipeline *made = SDL_CreateGPUGraphicsPipeline(gpu, &(SDL_GPUGraphicsPipelineCreateInfo){
        .vertex_shader = caster_vertex, .fragment_shader = map == MAP_BARE ? bare_pixel : caster_pixel, .vertex_input_state = {buffers, has_set ? 1u : 2u, places, 2},
        .primitive_type = c->strip ? SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP : SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
        .rasterizer_state = {.cull_mode = cull, .front_face = SDL_GPU_FRONTFACE_CLOCKWISE, .enable_depth_clip = map != MAP_SUN, .enable_depth_bias = map == MAP_SUN, .depth_bias_slope_factor = map == MAP_SUN ? 1.5f : 0.0f},
        .depth_stencil_state = {.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL, .enable_depth_test = map != MAP_BARE, .enable_depth_write = map != MAP_BARE}, .target_info = target});
    if (!made)
        log_line("looks: no pipeline for a shadow: %s", SDL_GetError());
    pipelines[pipeline_count++] = (caster_pipeline_t){key, made};
    return made;
}

static void draw_caster(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const caster_t *c, const D3DMATRIX *space, map_t map, SDL_GPUBuffer *nothing)
{
    SDL_GPUGraphicsPipeline *pipeline = caster_pipeline(c, map);
    if (!pipeline)
        return;
    caster_block_t all = {.to_clip = times(&c->world, space), .world = c->world, .space = *space};
    looks_sway(c->kind, all.wind);
    const float cut[4] = {c->limit, NEAR_GROUND};
    SDL_BindGPUGraphicsPipeline(pass, pipeline);
    SDL_BindGPUVertexBuffers(pass, 0, (SDL_GPUBufferBinding[]){{c->vertices, c->vertex_offset}, {nothing, 0}}, 2);
    SDL_BindGPUFragmentSamplers(pass, 0, (SDL_GPUTextureSamplerBinding[]){c->picture, {ground_depth, plain}}, map == MAP_BARE ? 2 : 1);
    SDL_PushGPUVertexUniformData(commands, 0, &all, sizeof all);
    SDL_PushGPUFragmentUniformData(commands, 0, cut, sizeof cut);
    if (c->indices) {
        SDL_BindGPUIndexBuffer(pass, &(SDL_GPUBufferBinding){c->indices, c->index_offset}, SDL_GPU_INDEXELEMENTSIZE_16BIT);
        SDL_DrawGPUIndexedPrimitives(pass, c->count, 1, c->first, c->base, 0);
    } else {
        SDL_DrawGPUPrimitives(pass, c->count, 1, c->first, 0);
    }
}

static bool is_in_part(const known_t *entry, const D3DMATRIX *space, float radius)
{
    if (!entry->measured)
        return true;
    for (int i = 0; i < 2; i++) {
        float at = entry->middle[0] * space->m[0][i] + entry->middle[1] * space->m[1][i] + entry->middle[2] * space->m[2][i] + space->m[3][i];
        if (fabsf(at) > 1.0f + entry->radius / radius)
            return false;
    }
    return true;
}

static void draw_maps(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *target, map_t map, SDL_GPUBuffer *nothing)
{
    SDL_GPUDepthStencilTargetInfo depth = {.texture = target, .clear_depth = 1.0f, .load_op = started ? SDL_GPU_LOADOP_LOAD : SDL_GPU_LOADOP_CLEAR, .store_op = SDL_GPU_STOREOP_STORE,
                                           .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE, .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE};
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(commands, NULL, 0, &depth);
    for (int part = 0; part < (map ? PARTS : 1); part++) {
        const D3DMATRIX *space = map ? (const D3DMATRIX *)block.sun_space[part] : &to_clip;
        SDL_GPUViewport place = map ? (SDL_GPUViewport){(float)(part * PART_SIZE), 0, PART_SIZE, PART_SIZE, 0.0f, 1.0f} : (SDL_GPUViewport){0, 0, (float)map_width, (float)map_height, 0.0f, 1.0f};
        SDL_SetGPUViewport(pass, &place);
        SDL_SetGPUScissor(pass, &(SDL_Rect){(int)place.x, 0, (int)place.w, (int)place.h});
        for (int i = 0; i < known_count; i++) {
            const known_t *entry = &known[i];
            if (entry->caster.vertices && !entry->done && (map ? !entry->caster.ground && is_in_part(entry, space, radii[part]) : entry->seen == frame))
                draw_caster(commands, pass, &entry->caster, space, map, nothing);
        }
        for (int i = 0; i < loose_count; i++)
            if (!map || !loose[i].ground)
                draw_caster(commands, pass, &loose[i], space, map, nothing);
    }
    SDL_EndGPURenderPass(pass);
}

static void draw_roof(SDL_GPUCommandBuffer *commands, SDL_GPUBuffer *nothing)
{
    float way[3] = {eye[0] - roof_middle[0], eye[1] - roof_middle[1], eye[2] - roof_middle[2]};
    if (roof_drawn && frame - roof_drawn < ROOF_FRAMES && dot(way, way) < ROOF_REACH / 8.0f * ROOF_REACH / 8.0f)
        return;
    roof_drawn = frame;
    memcpy(roof_middle, eye, sizeof eye);
    D3DMATRIX *m = &block.roof_space;
    memset(m, 0, sizeof *m);
    m->m[0][0] = m->m[2][1] = 1.0f / ROOF_REACH;
    m->m[1][2] = -1.0f / (2.0f * ROOF_DEEP);
    m->m[3][0] = -eye[0] / ROOF_REACH;
    m->m[3][1] = -eye[2] / ROOF_REACH;
    m->m[3][2] = eye[1] / (2.0f * ROOF_DEEP) + 0.5f;
    m->m[3][3] = 1.0f;
    SDL_GPUDepthStencilTargetInfo depth = {.texture = roof_map, .clear_depth = 1.0f, .load_op = SDL_GPU_LOADOP_CLEAR, .store_op = SDL_GPU_STOREOP_STORE, .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE,
                                           .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE};
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(commands, NULL, 0, &depth);
    for (int i = 0; i < known_count; i++) {
        const known_t *entry = &known[i];
        if (entry->caster.vertices && entry->measured && !entry->caster.ground && entry->caster.limit < 2.0f / 255.0f && entry->radius > SMALLEST && !snow_is_figure(entry->caster.points) &&
            is_in_part(entry, m, ROOF_REACH))
            draw_caster(commands, pass, &entry->caster, m, MAP_SUN, nothing);
    }
    SDL_EndGPURenderPass(pass);
}

void looks_whole(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *target, SDL_GPUGraphicsPipeline *pipeline, const SDL_GPUTextureSamplerBinding *pictures, Uint32 count)
{
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(commands, &(SDL_GPUColorTargetInfo){.texture = target, .load_op = SDL_GPU_LOADOP_DONT_CARE, .store_op = SDL_GPU_STOREOP_STORE}, 1, NULL);
    SDL_BindGPUGraphicsPipeline(pass, pipeline);
    SDL_BindGPUFragmentSamplers(pass, 0, pictures, count);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
}

void looks_prepare(SDL_GPUCommandBuffer *commands, SDL_GPUBuffer *nothing)
{
    if (!on || !viewed)
        return;
    if (is_seasonal() && !started)
        draw_roof(commands, nothing);
    if (amount[SCENE_SHADOWS] > 0.0f)
        draw_maps(commands, sun_map, MAP_SUN, nothing);
    if (needs_depth())
        draw_maps(commands, depth_map, MAP_VIEW, nothing);
    if (amount[SCENE_TRACED] > 0.0f) {
        trace_block_t trace = {.size = {1.0f / (float)map_width, 1.0f / (float)map_height}};
        memcpy(trace.lens, block.lens, sizeof trace.lens);
        for (int i = 0; i < 3; i++)
            trace.to_sun[i] = to_sun[0] * view.m[0][i] + to_sun[1] * view.m[1][i] + to_sun[2] * view.m[2][i];
        trace.to_sun[3] = 1.0f;
        SDL_PushGPUFragmentUniformData(commands, 0, &trace, sizeof trace);
        looks_whole(commands, traced_map, trace_pipeline, &(SDL_GPUTextureSamplerBinding){depth_map, plain}, 1);
        looks_whole(commands, shade_map, smooth_pipeline, (SDL_GPUTextureSamplerBinding[]){{traced_map, soft}, {depth_map, plain}}, 2);
    }
    for (int i = 0; i < known_count; i++)
        known[i].done = true;
    loose_count = 0;
    started = true;
}

void looks_bind(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, SDL_GPUTexture *white)
{
    if (!on || !viewed)
        return;
    SDL_BindGPUFragmentSamplers(pass, 9, (SDL_GPUTextureSamplerBinding[]){{sun_map, compared}, {amount[SCENE_TRACED] > 0.0f ? shade_map : white, plain}, {amount[SCENE_TRACED] > 0.0f ? depth_map : white, plain}, {roof_map, compared}, {patterns, around_sharp}}, 5);
    SDL_PushGPUFragmentUniformData(commands, 1, &block, sizeof block);
}

SDL_GPURenderPass *looks_begin_ground(SDL_GPUCommandBuffer *commands, D3DMATRIX *space)
{
    if (!ground_color) {
        ground_color = looks_map(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, GROUND_SIZE, GROUND_SIZE, false);
        ground_kind = looks_map(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, GROUND_SIZE, GROUND_SIZE, false);
        ground_depth = looks_map(SDL_GPU_TEXTUREFORMAT_D32_FLOAT, GROUND_SIZE, GROUND_SIZE, true);
    }
    if (!ground_color || !ground_kind || !ground_depth)
        return NULL;
    const float cell = 2.0f * GROUND_REACH / GROUND_SIZE;
    ground_middle[0] = floorf(eye[0] / cell) * cell;
    ground_middle[1] = floorf(eye[2] / cell) * cell;
    D3DMATRIX back = {0}, above = {0};
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++)
            back.m[i][j] = view.m[j][i];
        back.m[3][i] = eye[i];
    }
    back.m[3][3] = above.m[3][3] = 1.0f;
    above.m[0][0] = above.m[2][1] = 1.0f / GROUND_REACH;
    above.m[1][2] = -1.0f / (2.0f * ROOF_DEEP);
    above.m[3][0] = -ground_middle[0] / GROUND_REACH;
    above.m[3][1] = -ground_middle[1] / GROUND_REACH;
    above.m[3][2] = eye[1] / (2.0f * ROOF_DEEP) + 0.5f;
    ground_space = above;
    *space = times(&back, &above);
    const SDL_GPUColorTargetInfo colors[] = {{.texture = ground_color, .load_op = SDL_GPU_LOADOP_CLEAR, .store_op = SDL_GPU_STOREOP_STORE}, {.texture = ground_kind, .load_op = SDL_GPU_LOADOP_CLEAR, .store_op = SDL_GPU_STOREOP_STORE}};
    SDL_GPUDepthStencilTargetInfo depth = {.texture = ground_depth, .clear_depth = 1.0f, .load_op = SDL_GPU_LOADOP_CLEAR, .store_op = SDL_GPU_STOREOP_STORE, .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE,
                                           .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE};
    return SDL_BeginGPURenderPass(commands, colors, 2, &depth);
}

static void add_spot(spots_block_t *block_of_spots, Uint32 *count, const known_t *entry)
{
    float more = entry->caster.kind == KIND_ITEM ? 0.55f : 2.2f;
    if (*count == SPOTS || entry->radius > 8.0f)
        return;
    memcpy(block_of_spots->spots[*count], entry->middle, sizeof entry->middle);
    block_of_spots->spots[(*count)++][3] = entry->radius + more;
}

void looks_clear_ground(SDL_GPUCommandBuffer *commands, SDL_GPUBuffer *nothing)
{
    static spots_block_t found;
    Uint32 count = 0;
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(commands, &(SDL_GPUColorTargetInfo){.texture = ground_kind, .load_op = SDL_GPU_LOADOP_LOAD, .store_op = SDL_GPU_STOREOP_STORE}, 1, NULL);
    for (int i = 0; i < known_count; i++) {
        known_t *entry = &known[i];
        bool special = entry->caster.kind == KIND_ITEM || entry->caster.kind == KIND_COURSE;
        if (!entry->caster.vertices || entry->caster.ground || !entry->caster.points || snow_is_figure(entry->caster.points))
            continue;
        if (special && !entry->measured)
            measure(entry);
        if (!is_in_part(entry, &ground_space, GROUND_REACH))
            continue;
        if (special)
            add_spot(&found, &count, entry);
        else if (entry->caster.limit < 2.0f / 255.0f)
            draw_caster(commands, pass, &entry->caster, &ground_space, MAP_BARE, nothing);
    }
    if (count) {
        const float cut[4] = {0.0f, -1.0f / (2.0f * ROOF_DEEP), 3.0f / (2.0f * ROOF_DEEP)};
        found.space = ground_space;
        SDL_BindGPUGraphicsPipeline(pass, spot_pipeline);
        SDL_BindGPUFragmentSamplers(pass, 0, &(SDL_GPUTextureSamplerBinding){ground_depth, plain}, 1);
        SDL_PushGPUVertexUniformData(commands, 0, &found, sizeof found);
        SDL_PushGPUFragmentUniformData(commands, 0, cut, sizeof cut);
        SDL_DrawGPUPrimitives(pass, 4, count, 0, 0);
    }
    SDL_EndGPURenderPass(pass);
}

static season_view_t season_view(SDL_GPUTexture *white, SDL_GPUTextureFormat format, SDL_GPUSampleCount samples, SDL_GPUTextureFormat depth)
{
    bool charted = looks_charts() && ground_color;
    season_view_t now = {.to_clip = &to_clip, .view = &view, .roof_space = &block.roof_space, .roof = {roof_map, compared}, .seen = {depth_map, plain}, .ground_color = {charted ? ground_color : white, soft},
                         .ground_kind = {charted ? ground_kind : white, soft}, .ground_depth = {charted ? ground_depth : white, plain}, .map_place = {ground_middle[0], ground_middle[1], 0.5f / GROUND_REACH, 2.0f * ROOF_DEEP},
                         .seconds = block.season[2], .water = water_level, .width = map_width * 2, .height = map_height * 2, .format = format, .samples = samples, .depth = depth};
    memcpy(now.eye, eye, sizeof eye);
    memcpy(now.sun, to_sun, sizeof to_sun);
    memcpy(now.fog, fog_shown, sizeof fog_shown);
    memcpy(now.lens, block.lens, sizeof now.lens);
    return now;
}

void looks_add_ground(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const float *fog, const float *fog_color, SDL_GPUTexture *tracks, SDL_GPUTextureFormat format, SDL_GPUSampleCount samples, SDL_GPUTextureFormat depth)
{
    grass_t grass = {.to_clip = &to_clip, .view = &view, .projection = &projection, .pictures = {{ground_color, soft}, {ground_kind, soft}, {ground_depth, plain}, {tracks, around}},
                     .map_place = {ground_middle[0], ground_middle[1], 0.5f / GROUND_REACH, 2.0f * ROOF_DEEP}, .amount = amount[SCENE_GRASS], .seconds = block.season[2],
                     .breeze = season == SEASON_SUMMER ? 0.35f * amount[SCENE_SEASON] : 0.0f, .season = season};
    memcpy(grass.eye, eye, sizeof eye);
    memcpy(grass.track_place, block.track_place, sizeof grass.track_place);
    memcpy(grass.fog, fog, sizeof grass.fog);
    memcpy(grass.fog_color, fog_color, sizeof grass.fog_color);
    if (grows())
        grass_draw(commands, pass, &grass, format, samples, depth);
    if (crowns.count) {
        season_view_t now = season_view(tracks, format, samples, depth);
        leaves_draw(commands, pass, &now, &crowns, amount[SCENE_SEASON], true);
    }
}

bool looks_adds(void)
{
    return viewed && is_seasonal();
}

void looks_add_air(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, SDL_GPUTexture *white, SDL_GPUTextureFormat format, SDL_GPUSampleCount samples, SDL_GPUTextureFormat depth)
{
    static const air_t kinds[] = {
        [SEASON_WINTER] = {.box = {26.0f, 14.0f, 26.0f}, .fall = {0.5f, -1.15f, 0.25f}, .color = {0.93f, 0.96f, 1.0f, 0.85f}, .size = 0.014f, .sway = 0.35f, .count = 9000, .type = AIR_SNOW},
        [SEASON_SPRING] = {.box = {24.0f, 9.0f, 24.0f}, .fall = {0.55f, -0.32f, 0.4f}, .color = {1.0f, 0.78f, 0.86f, 0.95f}, .size = 0.026f, .sway = 0.6f, .count = 260, .type = AIR_PETAL},
        [SEASON_SUMMER] = {.box = {34.0f, 6.0f, 34.0f}, .fall = {0.05f, 0.0f, 0.03f}, .color = {0.86f, 1.0f, 0.35f, 1.0f}, .size = 0.12f, .sway = 0.9f, .count = 170, .type = AIR_FIREFLY},
    }, pollen = {.box = {16.0f, 8.0f, 16.0f}, .fall = {0.28f, -0.03f, 0.2f}, .color = {1.0f, 0.97f, 0.72f, 0.7f}, .size = 0.0065f, .sway = 0.45f, .count = 1300, .type = AIR_POLLEN};
    const float strong = amount[SCENE_SEASON], low = season == SEASON_AUTUMN ? 0.015f : season == SEASON_SUMMER ? 0.024f * swamp : 0.0f;
    season_view_t now = season_view(white, format, samples, depth);
    mist_draw(commands, pass, &now, 0.26f * strong, water_level > NO_WATER ? low * strong : 0.0f, season == SEASON_AUTUMN ? 2.6f : 1.3f);
    if (crowns.count)
        leaves_draw(commands, pass, &now, &crowns, strong, false);
    puffs_draw(commands, pass, &now, strong);
    for (int i = 0; i < 2; i++) {
        air_t air = i ? pollen : kinds[season];
        if (season == SEASON_AUTUMN || (i && season != SEASON_SPRING) || (air.type == AIR_FIREFLY && water_level == NO_WATER))
            continue;
        air.to_clip = &to_clip;
        air.view = &view;
        air.roof_space = &block.roof_space;
        air.roof = roof_map;
        air.compared = compared;
        air.seconds = block.season[2];
        air.level = water_level;
        air.count = (uint32_t)((float)air.count * strong * (air.type == AIR_FIREFLY ? swamp : 1.0f));
        memcpy(air.eye, eye, sizeof eye);
        air_draw(commands, pass, &air, format, samples, depth);
    }
}

bool looks_finishes(void)
{
    return on && viewed && (amount[SCENE_GLOW] > 0.0f || amount[SCENE_MOOD] > 0.0f);
}

void looks_finish(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *picture, bool readable, SDL_GPUTextureFormat format, UINT width, UINT height, SDL_GPUTexture *white)
{
    finish_t finish = {.glow = amount[SCENE_GLOW], .colors = amount[SCENE_MOOD], .wide = (float)width / (float)height, .depth = needs_depth() ? depth_map : white, .plain = plain, .soft = soft};
    float at[4];
    for (int i = 0; i < 4; i++)
        at[i] = sun_shown[0] * to_clip.m[0][i] + sun_shown[1] * to_clip.m[1][i] + sun_shown[2] * to_clip.m[2][i];
    if (at[3] > 0.0f) {
        finish.sun_x = at[0] / at[3] * 0.5f + 0.5f;
        finish.sun_y = 0.5f - at[1] / at[3] * 0.5f;
        finish.sun_seen = SDL_clamp((at[3] - 0.55f) / 0.35f, 0.0f, 1.0f);
    }
    finish_prepare(commands, &finish, picture, readable, format, width, height);
}

void looks_finish_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, SDL_GPUTextureFormat format, SDL_GPUSampleCount samples, SDL_GPUTextureFormat depth)
{
    finish_draw(commands, pass, format, samples, depth);
}
