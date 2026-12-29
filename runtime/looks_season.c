#include "looks_inner.h"

#include <math.h>
#include <string.h>

#include "log.h"
#include "look_shaders.h"

#pragma code_seg(".r9$m")

#define PIPELINES 8
#define PUFFS 96
#define FALLING 10
#define LYING 300
#define LEAST_SPEED 3.0f
#define FULL_SPEED 9.0f

typedef struct {
    const char *name;
    SDL_GPUShader *vertex, *pixel;
    bool blends, tests, writes;
    int count;
    struct {
        SDL_GPUTextureFormat format, depth;
        SDL_GPUSampleCount samples;
        SDL_GPUGraphicsPipeline *pipeline;
    } made[PIPELINES];
} effect_t;

typedef struct {
    float place[3], way[3], color[3], size, grows, age, life, alpha, drag, falls;
    puff_kind_t kind;
} puff_t;

typedef struct {
    D3DMATRIX to_clip;
    float eye[4], map_place[4], sun[4], look[4], crowns[CROWNS][4], colors[CROWNS][4];
} leaves_block_t;

typedef struct {
    D3DMATRIX to_clip;
    float eye[4], right[4], up[4], map_place[4], places[PUFFS][4], looks[PUFFS][4];
} puffs_block_t;

typedef struct {
    D3DMATRIX roof_space;
    float lens[4], screen[4];
} puffs_look_t;

typedef struct {
    float lens[4], right[4], up[4], ahead[4], eye[4], color[4], low[4];
} mist_block_t;

static SDL_GPUDevice *gpu;
static effect_t falling = {.name = "falling leaves", .blends = true, .tests = true}, lying = {.name = "fallen leaves", .tests = true, .writes = true}, dust = {.name = "dust", .blends = true, .tests = true},
                mist = {.name = "mist", .blends = true};
static puff_t puffs[PUFFS];
static int puff_count;

bool season_start(SDL_GPUDevice *device, SDL_GPUShader *whole)
{
    gpu = device;
    falling.vertex = lying.vertex = SHADER(leaf_vert, true, 2, 1);
    falling.pixel = lying.pixel = SHADER(leaf_frag, false, 1, 1);
    dust.vertex = SHADER(puff_vert, true, 2, 1);
    dust.pixel = SHADER(puff_frag, false, 2, 1);
    mist.vertex = whole;
    mist.pixel = SHADER(mist_frag, false, 1, 1);
    return falling.vertex && falling.pixel && dust.vertex && dust.pixel && mist.pixel;
}

static SDL_GPUGraphicsPipeline *pipeline_for(effect_t *effect, const season_view_t *now)
{
    for (int i = 0; i < effect->count; i++)
        if (effect->made[i].format == now->format && effect->made[i].samples == now->samples && effect->made[i].depth == now->depth)
            return effect->made[i].pipeline;
    if (effect->count == PIPELINES)
        return NULL;
    const SDL_GPUColorTargetBlendState blend = {.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA, .dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, .color_blend_op = SDL_GPU_BLENDOP_ADD,
                                                .src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO, .dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE, .alpha_blend_op = SDL_GPU_BLENDOP_ADD, .enable_blend = effect->blends};
    bool deep = now->depth != 0;
    SDL_GPUGraphicsPipeline *made = SDL_CreateGPUGraphicsPipeline(gpu, &(SDL_GPUGraphicsPipelineCreateInfo){
        .vertex_shader = effect->vertex, .fragment_shader = effect->pixel, .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST, .multisample_state = {.sample_count = now->samples}, .rasterizer_state = {.enable_depth_clip = true},
        .depth_stencil_state = {.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL, .enable_depth_test = deep && effect->tests, .enable_depth_write = deep && effect->writes},
        .target_info = {.color_target_descriptions = &(SDL_GPUColorTargetDescription){.format = now->format, .blend_state = blend}, .num_color_targets = 1, .depth_stencil_format = now->depth, .has_depth_stencil_target = deep}});
    if (!made)
        log_line("looks: no %s: %s", effect->name, SDL_GetError());
    effect->made[effect->count].format = now->format;
    effect->made[effect->count].samples = now->samples;
    effect->made[effect->count].depth = now->depth;
    effect->made[effect->count++].pipeline = made;
    return made;
}

static void sides(const D3DMATRIX *view, float *right, float *up, float *ahead)
{
    for (int i = 0; i < 3; i++) {
        right[i] = view->m[i][0];
        up[i] = view->m[i][1];
        if (ahead)
            ahead[i] = view->m[i][2];
    }
}

void leaves_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const season_view_t *now, const crowns_t *crowns, float amount, bool on_ground)
{
    effect_t *effect = on_ground ? &lying : &falling;
    SDL_GPUGraphicsPipeline *pipeline = crowns->count ? pipeline_for(effect, now) : NULL;
    if (!pipeline)
        return;
    leaves_block_t block = {.to_clip = *now->to_clip, .look = {(float)crowns->count, now->seconds, on_ground ? 1.0f : 0.0f, now->water}};
    memcpy(block.eye, now->eye, sizeof now->eye);
    memcpy(block.map_place, now->map_place, sizeof block.map_place);
    memcpy(block.sun, now->sun, sizeof now->sun);
    memcpy(block.crowns, crowns->places, sizeof block.crowns);
    memcpy(block.colors, crowns->colors, sizeof block.colors);
    SDL_BindGPUGraphicsPipeline(pass, pipeline);
    SDL_BindGPUVertexSamplers(pass, 0, (SDL_GPUTextureSamplerBinding[]){now->ground_depth, now->ground_kind}, 2);
    SDL_BindGPUFragmentSamplers(pass, 0, &now->roof, 1);
    SDL_PushGPUVertexUniformData(commands, 0, &block, sizeof block);
    SDL_PushGPUFragmentUniformData(commands, 0, now->roof_space, sizeof *now->roof_space);
    SDL_DrawGPUPrimitives(pass, 6, (Uint32)((float)(on_ground ? LYING : FALLING) * amount + 0.5f) * (Uint32)crowns->count, 0, 0);
}

float season_chance(void)
{
    static uint32_t last = 0x2545F491;
    last ^= last << 13;
    last ^= last >> 17;
    last ^= last << 5;
    return (float)(last >> 8) / 16777216.0f;
}

static float around(float size)
{
    return (season_chance() * 2.0f - 1.0f) * size;
}

static puff_t *new_puff(puff_kind_t kind, const float *place, const float *color)
{
    if (puff_count == PUFFS)
        return NULL;
    puff_t *puff = &puffs[puff_count++];
    *puff = (puff_t){.kind = kind};
    memcpy(puff->place, place, sizeof puff->place);
    memcpy(puff->color, color, sizeof puff->color);
    return puff;
}

void puffs_hoof(const float *place, const float *way, float seconds, hoof_dust_t type, const float *leaf)
{
    static const float snow[3] = {0.95f, 0.97f, 1.0f}, earth[3] = {1.12f, 1.08f, 1.0f};
    static float owed;
    float speed = sqrtf(way[0] * way[0] + way[2] * way[2]), fast = SDL_clamp((speed - LEAST_SPEED) / (FULL_SPEED - LEAST_SPEED), 0.0f, 1.0f);
    owed = SDL_min(owed + fast * seconds * (type == HOOF_SNOW ? 60.0f : 30.0f), 5.0f);
    for (; owed >= 1.0f; owed -= 1.0f) {
        const float at[3] = {place[0] + around(0.12f), place[1] + 0.05f, place[2] + around(0.12f)};
        bool lump = type == HOOF_SNOW && season_chance() < 0.4f, litter = leaf && season_chance() < 0.75f;
        puff_t *puff = new_puff(litter ? PUFF_LEAF : type == HOOF_SNOW ? PUFF_SNOW : PUFF_DUST, at, litter ? leaf : type == HOOF_SNOW ? snow : earth);
        if (!puff)
            return;
        float carried = litter ? 0.35f : lump ? 0.3f : 0.16f, strong = 0.5f + 0.5f * fast;
        puff->way[0] = way[0] * carried + around(litter ? 1.3f : 0.5f);
        puff->way[2] = way[2] * carried + around(litter ? 1.3f : 0.5f);
        puff->way[1] = strong * (litter ? 1.6f + season_chance() * 1.4f : lump ? 1.4f + season_chance() * 1.3f : 0.35f + season_chance() * 0.5f);
        puff->falls = litter ? 2.6f : lump ? 7.0f : 0.25f;
        puff->drag = litter ? 1.1f : lump ? 0.4f : 1.9f;
        puff->life = litter ? 1.7f : lump ? 0.6f : 0.9f + season_chance() * 0.7f;
        puff->size = litter ? 0.05f : lump ? 0.026f : 0.17f;
        puff->grows = litter || lump ? 0.0f : 0.8f;
        puff->alpha = litter ? 1.0f : lump ? 0.95f : type == HOOF_SNOW ? 0.8f : 0.6f;
    }
}

void puffs_breath(const float *mouth, const float *ahead, const float *way, float wide)
{
    static const float white[3] = {0.96f, 0.98f, 1.0f};
    puff_t *puff = new_puff(PUFF_SOFT, mouth, white);
    if (!puff)
        return;
    for (int i = 0; i < 3; i++)
        puff->way[i] = way[i] * 0.85f + ahead[i] * 0.55f * wide + around(0.08f);
    puff->way[1] -= 0.12f;
    puff->falls = -0.35f;
    puff->drag = 1.5f;
    puff->life = 0.9f + season_chance() * 0.5f;
    puff->size = 0.05f * wide;
    puff->grows = 0.2f * wide;
    puff->alpha = 0.34f;
}

void puffs_wisp(const float *place)
{
    static const float white[3] = {0.97f, 0.985f, 1.0f};
    puff_t *puff = new_puff(PUFF_WISP, place, white);
    if (!puff)
        return;
    float speed = 3.5f + season_chance() * 2.5f;
    puff->way[0] = 0.8f * speed;
    puff->way[2] = 0.6f * speed;
    puff->life = 1.5f + season_chance() * 0.8f;
    puff->size = 0.4f + season_chance() * 0.35f;
    puff->grows = 0.15f;
    puff->alpha = 0.16f;
}

void puffs_move(float seconds)
{
    int kept = 0;
    for (int i = 0; i < puff_count; i++) {
        puff_t puff = puffs[i];
        puff.age += seconds;
        if (puff.age >= puff.life)
            continue;
        float slower = expf(-puff.drag * seconds);
        puff.way[1] -= puff.falls * seconds;
        for (int k = 0; k < 3; k++) {
            puff.way[k] *= slower;
            puff.place[k] += puff.way[k] * seconds;
        }
        puff.size += puff.grows * seconds;
        puffs[kept++] = puff;
    }
    puff_count = kept;
}

void puffs_forget(void)
{
    puff_count = 0;
}

void puffs_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const season_view_t *now, float amount)
{
    SDL_GPUGraphicsPipeline *pipeline = puff_count ? pipeline_for(&dust, now) : NULL;
    if (!pipeline)
        return;
    puffs_block_t block = {.to_clip = *now->to_clip};
    puffs_look_t look = {.roof_space = *now->roof_space, .screen = {1.0f / (float)now->width, 1.0f / (float)now->height}};
    memcpy(look.lens, now->lens, sizeof look.lens);
    memcpy(block.eye, now->eye, sizeof now->eye);
    memcpy(block.map_place, now->map_place, sizeof block.map_place);
    sides(now->view, block.right, block.up, NULL);
    for (int i = 0; i < puff_count; i++) {
        const puff_t *puff = &puffs[i];
        float part = puff->age / puff->life, shown = SDL_min(part / 0.12f, 1.0f) * (puff->kind == PUFF_LEAF ? SDL_min((1.0f - part) / 0.15f, 1.0f) : 1.0f - part);
        memcpy(block.places[i], puff->place, sizeof puff->place);
        block.places[i][3] = puff->size;
        memcpy(block.looks[i], puff->color, sizeof puff->color);
        block.looks[i][3] = (float)puff->kind + SDL_clamp(shown * puff->alpha * (puff->kind == PUFF_LEAF ? 1.0f : 0.35f + 0.65f * amount), 0.0f, 0.99f);
    }
    SDL_BindGPUGraphicsPipeline(pass, pipeline);
    SDL_BindGPUVertexSamplers(pass, 0, (SDL_GPUTextureSamplerBinding[]){now->ground_color, now->ground_kind}, 2);
    SDL_BindGPUFragmentSamplers(pass, 0, (SDL_GPUTextureSamplerBinding[]){now->roof, now->seen}, 2);
    SDL_PushGPUVertexUniformData(commands, 0, &block, sizeof block);
    SDL_PushGPUFragmentUniformData(commands, 0, &look, sizeof look);
    SDL_DrawGPUPrimitives(pass, 6, (Uint32)puff_count, 0, 0);
}

void mist_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const season_view_t *now, float haze, float low, float high)
{
    SDL_GPUGraphicsPipeline *pipeline = haze > 0.0f || low > 0.0f ? pipeline_for(&mist, now) : NULL;
    if (!pipeline)
        return;
    mist_block_t block = {.eye = {now->eye[0], now->eye[1], now->eye[2], now->seconds}, .color = {now->fog[0], now->fog[1], now->fog[2], haze}, .low = {low, now->water, high, 0.42f}};
    memcpy(block.lens, now->lens, sizeof block.lens);
    sides(now->view, block.right, block.up, block.ahead);
    SDL_BindGPUGraphicsPipeline(pass, pipeline);
    SDL_BindGPUFragmentSamplers(pass, 0, &now->seen, 1);
    SDL_PushGPUFragmentUniformData(commands, 0, &block, sizeof block);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
}
