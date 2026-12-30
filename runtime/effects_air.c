#include "effects_inner.h"

#include <math.h>
#include <string.h>

#include "effect_shaders.h"
#include "film.h"
#include "log.h"

#pragma code_seg(".r9$m")

#define WAYS 8
#define ROOF_SIZE 1024
#define ROOF_REACH 42.0f
#define ROOF_MOVED 4.0f
#define ROOF_LASTS 1500000000u
#define POINTS 128
#define PICTURES 8
#define CHOOSE_AGAIN 15
#define LEAVES_REACH 46.0f

typedef enum { FLAKE, PETAL, FLOATING_SEED, POLLEN, DROP, SPLASH } floating_t;

typedef struct {
    D3DMATRIX to_clip;
    float eye[4], right[4], up[4], box[4], fall[4], look[4], roof[4];
} air_block_t;

typedef struct {
    D3DMATRIX to_clip;
    float eye[4], sun[4], roof[4], look[4], places[POINTS][4], looks[POINTS][4];
} leaves_block_t;

typedef struct {
    float box[3], size, fall[3], sway, color[4];
    floating_t kind;
    float least;
    int count[STRENGTHS];
} floating_kind_t;

typedef struct {
    SDL_GPUTextureSamplerBinding picture;
    int count;
    float places[POINTS][4], looks[POINTS][4];
} tree_t;

static const floating_kind_t snowfall = {{26.0f, 14.0f, 26.0f}, 0.021f, {0.5f, -1.15f, 0.25f}, 0.35f, {0.93f, 0.96f, 1.0f, 0.85f}, FLAKE, 1.5f, {0, 2500, 5000, 9000, 14000}},
                             petals = {{24.0f, 9.0f, 24.0f}, 0.030f, {0.55f, -0.32f, 0.4f}, 0.6f, {1.0f, 0.78f, 0.86f, 0.95f}, PETAL, 1.8f, {0, 160, 300, 520, 850}},
                             fluff = {{30.0f, 8.0f, 30.0f}, 0.045f, {0.42f, -0.03f, 0.3f}, 0.5f, {1.0f, 1.0f, 0.97f, 0.9f}, FLOATING_SEED, 2.2f, {0, 40, 80, 130, 200}},
                             pollen = {{16.0f, 8.0f, 16.0f}, 0.0065f, {0.28f, -0.03f, 0.2f}, 0.45f, {1.0f, 0.97f, 0.72f, 0.7f}, POLLEN, 1.0f, {0, 300, 700, 1300, 2000}};
static const floating_kind_t drops = {{22.0f, 13.0f, 22.0f}, 0.20f, {1.3f, -10.5f, 1.0f}, 0.0f, {0.80f, 0.86f, 0.93f, 0.42f}, DROP, 0.55f, {0, 2600, 5200, 9500}},
                             splashes = {{18.0f, 1.0f, 18.0f}, 0.035f, {0.0f, 0.0f, 0.0f}, 0.0f, {0.86f, 0.91f, 0.96f, 0.75f}, SPLASH, 1.2f, {0, 500, 1100, 2200}};
static const int leaves_each[STRENGTHS] = {0, 6, 14, 22, 34};

static SDL_GPUDevice *gpu;
static SDL_GPUShader *air_vertex, *air_pixel, *leaf_vertex, *leaf_pixel;
static SDL_GPUSampler *plain;
static roof_map_t roof;
static struct {
    SDL_GPUGraphicsPipeline *air, *leaves;
    SDL_GPUTextureFormat format;
    SDL_GPUSampleCount samples;
} ways[WAYS];
static int way_count;
static tree_t trees[PICTURES];
static int tree_count;

bool air_start(SDL_GPUDevice *device)
{
    gpu = device;
    air_vertex = SHADER(device, air_vert, true, 1, 1);
    air_pixel = SHADER(device, air_frag, false, 0, 1);
    leaf_vertex = SHADER(device, leaf_vert, true, 2, 1);
    leaf_pixel = SHADER(device, leaf_frag, false, 0, 0);
    plain = SDL_CreateGPUSampler(gpu, &(SDL_GPUSamplerCreateInfo){.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE, .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE});
    return air_vertex && air_pixel && leaf_vertex && leaf_pixel && plain;
}

SDL_GPUGraphicsPipeline *effects_floating(SDL_GPUDevice *device, SDL_GPUShader *vertex, SDL_GPUShader *pixel, const surroundings_t *around)
{
    const SDL_GPUColorTargetBlendState blend = {SDL_GPU_BLENDFACTOR_SRC_ALPHA, SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_GPU_BLENDOP_ADD, SDL_GPU_BLENDFACTOR_ZERO, SDL_GPU_BLENDFACTOR_ONE, SDL_GPU_BLENDOP_ADD, .enable_blend = true};
    SDL_GPUGraphicsPipeline *made = SDL_CreateGPUGraphicsPipeline(device, &(SDL_GPUGraphicsPipelineCreateInfo){.vertex_shader = vertex, .fragment_shader = pixel, .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP,
        .rasterizer_state = {.enable_depth_clip = true}, .multisample_state = {.sample_count = around->samples}, .depth_stencil_state = {.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL, .enable_depth_test = true},
        .target_info = {.color_target_descriptions = &(SDL_GPUColorTargetDescription){.format = around->format, .blend_state = blend}, .num_color_targets = 1, .depth_stencil_format = around->depth, .has_depth_stencil_target = true}});
    if (!made)
        log_line("effects: nothing in the air: %s", SDL_GetError());
    return made;
}

static int way_for(const surroundings_t *around)
{
    for (int i = 0; i < way_count; i++)
        if (ways[i].format == around->format && ways[i].samples == around->samples)
            return i;
    if (way_count == WAYS)
        return -1;
    ways[way_count].format = around->format;
    ways[way_count].samples = around->samples;
    ways[way_count].air = effects_floating(gpu, air_vertex, air_pixel, around);
    ways[way_count].leaves = effects_season() == SEASON_AUTUMN ? effects_floating(gpu, leaf_vertex, leaf_pixel, around) : NULL;
    return way_count++;
}

void air_make_ready(const surroundings_t *around)
{
    way_for(around);
}

void air_prepare(SDL_GPUCommandBuffer *commands, SDL_GPUBuffer *nothing)
{
    const float *eye = effects_scene.eye;
    if (roof.depth && film_nanoseconds() - roof.drawn < ROOF_LASTS && fabsf(eye[0] - roof.middle[0]) < ROOF_MOVED && fabsf(eye[2] - roof.middle[1]) < ROOF_MOVED && fabsf(eye[1] - roof.height) < ROOF_MOVED * 4.0f)
        return;
    if (!roof.depth)
        roof.depth = effects_map(gpu, SDL_GPU_TEXTUREFORMAT_D32_FLOAT, ROOF_SIZE, ROOF_SIZE, true);
    if (!roof.depth)
        return;
    const float cell = 2.0f * ROOF_REACH / ROOF_SIZE;
    roof.reach = ROOF_REACH;
    roof.drawn = film_nanoseconds();
    roof.height = eye[1];
    roof.middle[0] = floorf(eye[0] / cell) * cell;
    roof.middle[1] = floorf(eye[2] / cell) * cell;
    memset(&roof.space, 0, sizeof roof.space);
    roof.space.m[0][0] = roof.space.m[2][1] = 1.0f / ROOF_REACH;
    roof.space.m[1][2] = -1.0f / (2.0f * GROUND_DEEP);
    roof.space.m[3][0] = -roof.middle[0] / ROOF_REACH;
    roof.space.m[3][1] = -roof.middle[1] / ROOF_REACH;
    roof.space.m[3][2] = eye[1] / (2.0f * GROUND_DEEP) + 0.5f;
    roof.space.m[3][3] = 1.0f;
    things_from_above(commands, roof.depth, &roof.space, ROOF_REACH, ROOF_SIZE, nothing);
}

static void place_of_roof(float *place)
{
    place[0] = roof.middle[0];
    place[1] = roof.middle[1];
    place[2] = roof.depth ? 0.5f / ROOF_REACH : 0.0f;
    place[3] = roof.height;
}

static uint32_t number_of(const float *place)
{
    uint32_t number = (uint32_t)(int32_t)floorf(place[0] * 16.0f) * 73856093u ^ (uint32_t)(int32_t)floorf(place[1] * 16.0f) * 19349663u ^ (uint32_t)(int32_t)floorf(place[2] * 16.0f) * 83492791u;
    number ^= number >> 15;
    number *= 2246822519u;
    return (number ^ number >> 13) & 0xFFFFFu;
}

static tree_t *tree_for(const SDL_GPUTextureSamplerBinding *picture)
{
    for (int i = 0; i < tree_count; i++)
        if (trees[i].picture.texture == picture->texture)
            return &trees[i];
    if (tree_count == PICTURES)
        return NULL;
    trees[tree_count] = (tree_t){.picture = *picture};
    return &trees[tree_count++];
}

static void choose_leaves(void)
{
    static unsigned chosen;
    static float share = 1.0f;
    const crown_t *crowns;
    const float *eye = effects_scene.eye;
    int count = things_crowns(&crowns), most = 0;
    if (tree_count && effects_scene.frame - chosen < CHOOSE_AGAIN)
        return;
    chosen = effects_scene.frame;
    tree_count = 0;
    int wanted[PICTURES] = {0};
    for (int i = 0; i < count; i++) {
        const crown_t *crown = &crowns[i];
        if (hypotf(crown->middle[0] - eye[0], crown->middle[2] - eye[2]) - crown->radius > LEAVES_REACH)
            continue;
        tree_t *tree = tree_for(&crown->picture);
        for (int k = 0; tree && k < crown->count; k++) {
            const float *point = crown->points[k];
            uint32_t number = number_of(point);
            float chance = (float)(number & 1023u) / 1024.0f, away = hypotf(point[0] - eye[0], point[2] - eye[2]), strong = SDL_clamp((share - chance) * 8.0f, 0.0f, 1.0f);
            if (away > LEAVES_REACH)
                continue;
            wanted[tree - trees]++;
            if (strong <= 0.0f || tree->count == POINTS)
                continue;
            memcpy(tree->places[tree->count], point, 3 * sizeof(float));
            tree->places[tree->count][3] = (float)number;
            tree->looks[tree->count][0] = point[3];
            tree->looks[tree->count][1] = point[4];
            tree->looks[tree->count++][2] = strong;
        }
    }
    for (int i = 0; i < tree_count; i++)
        most = SDL_max(most, wanted[i]);
    share += (SDL_min((float)POINTS * 0.85f / (float)SDL_max(most, 1), 1.125f) - share) * 0.35f;
}

static void draw_leaves(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, strength_t strength, SDL_GPUGraphicsPipeline *pipeline)
{
    static leaves_block_t block;
    choose_leaves();
    if (!pipeline || !tree_count || !roof.depth)
        return;
    SDL_BindGPUGraphicsPipeline(pass, pipeline);
    block.to_clip = effects_scene.to_clip;
    memcpy(block.eye, effects_scene.eye, sizeof effects_scene.eye);
    block.eye[3] = effects_scene.seconds;
    memcpy(block.sun, effects_scene.to_sun, sizeof effects_scene.to_sun);
    place_of_roof(block.roof);
    for (int i = 0; i < tree_count; i++) {
        const tree_t *tree = &trees[i];
        if (!tree->count)
            continue;
        block.look[0] = (float)tree->count;
        block.look[1] = 0.6f + 0.6f * effects_scene.wind;
        block.look[2] = LEAVES_REACH;
        block.look[3] = 3.0f / (effects_scene.projection.m[1][1] * (float)effects_scene.height);
        memcpy(block.places, tree->places, sizeof block.places);
        memcpy(block.looks, tree->looks, sizeof block.looks);
        SDL_BindGPUVertexSamplers(pass, 0, (SDL_GPUTextureSamplerBinding[]){tree->picture, {roof.depth, plain}}, 2);
        SDL_PushGPUVertexUniformData(commands, 0, &block, sizeof block);
        SDL_DrawGPUPrimitives(pass, 4, (Uint32)(tree->count * leaves_each[strength]), 0, 0);
    }
}

static void draw_floating(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, strength_t strength, SDL_GPUGraphicsPipeline *pipeline, const floating_kind_t *kind)
{
    const D3DMATRIX *view = &effects_scene.view;
    if (!pipeline || !roof.depth)
        return;
    air_block_t block = {.to_clip = effects_scene.to_clip, .right = {view->m[0][0], view->m[1][0], view->m[2][0]}, .up = {view->m[0][1], view->m[1][1], view->m[2][1]}, .look = {(float)kind->kind, kind->least / (effects_scene.projection.m[1][1] * (float)effects_scene.height)}};
    float look[8] = {kind->color[0], kind->color[1], kind->color[2], kind->color[3], (float)kind->kind};
    memcpy(block.eye, effects_scene.eye, sizeof effects_scene.eye);
    block.eye[3] = effects_scene.seconds;
    memcpy(block.box, kind->box, 4 * sizeof(float));
    memcpy(block.fall, kind->fall, 4 * sizeof(float));
    place_of_roof(block.roof);
    SDL_BindGPUGraphicsPipeline(pass, pipeline);
    SDL_BindGPUVertexSamplers(pass, 0, &(SDL_GPUTextureSamplerBinding){roof.depth, plain}, 1);
    SDL_PushGPUVertexUniformData(commands, 0, &block, sizeof block);
    SDL_PushGPUFragmentUniformData(commands, 0, look, sizeof look);
    SDL_DrawGPUPrimitives(pass, 4, (Uint32)kind->count[strength], 0, 0);
}

void rain_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, rain_t strength, const surroundings_t *around)
{
    int way = way_for(around);
    if (way < 0)
        return;
    draw_floating(commands, pass, (strength_t)strength, ways[way].air, &splashes);
    draw_floating(commands, pass, (strength_t)strength, ways[way].air, &drops);
}

const roof_map_t *air_roof(void)
{
    return roof.depth ? &roof : NULL;
}

void air_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, strength_t strength, const surroundings_t *around)
{
    int way = way_for(around);
    if (way < 0)
        return;
    switch (effects_season()) {
    case SEASON_AUTUMN:
        draw_leaves(commands, pass, strength, ways[way].leaves);
        break;
    case SEASON_WINTER:
        if (!settings.rain)
            draw_floating(commands, pass, strength, ways[way].air, &snowfall);
        break;
    case SEASON_SPRING:
        draw_floating(commands, pass, strength, ways[way].air, &petals);
        draw_floating(commands, pass, strength, ways[way].air, &pollen);
        break;
    case SEASON_SUMMER:
        draw_floating(commands, pass, strength, ways[way].air, &fluff);
        draw_floating(commands, pass, strength, ways[way].air, &pollen);
        break;
    }
}
