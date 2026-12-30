#include "effects_puffs.h"
#include "effects_inner.h"

#include <math.h>
#include <string.h>

#include "effect_shaders.h"
#include "film.h"
#include "log.h"
#include "options.h"
#include "packs.h"

#pragma code_seg(".r9$m")

#define WAYS 8
#define PUFFS 96
#define BREATHERS 16
#define LEAST_SPEED 2.6f
#define FULL_SPEED 9.0f
#define HEAD_AHEAD 0.5f
#define NEAR_ENOUGH 25.0f

typedef enum { SOFT, DUST, SNOW } puff_kind_t;

typedef struct {
    float place[3], way[3], size, grows, age, life, alpha, drag, falls, ground;
    puff_kind_t kind;
} puff_t;

typedef struct {
    D3DMATRIX to_clip;
    float eye[4], right[4], up[4], above[4], places[PUFFS][4], looks[PUFFS][4];
} puffs_block_t;

typedef struct {
    const void *vertices;
    float phase, owed;
    uint32_t mouth, size;
    bool speaks;
} breather_t;

static SDL_GPUDevice *gpu;
static SDL_GPUShader *vertex, *pixel;
static SDL_GPUSampler *plain;
static struct {
    SDL_GPUGraphicsPipeline *pipeline;
    SDL_GPUTextureFormat format;
    SDL_GPUSampleCount samples;
} ways[WAYS];
static int way_count, puff_count, breather_count;
static puff_t puffs[PUFFS];
static breather_t breathers[BREATHERS];
static bool wanted;

bool puffs_start(SDL_GPUDevice *device)
{
    gpu = device;
    vertex = SHADER(device, puff_vert, true, 2, 1);
    pixel = SHADER(device, puff_frag, false, 0, 0);
    plain = SDL_CreateGPUSampler(gpu, &(SDL_GPUSamplerCreateInfo){.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE, .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE});
    return vertex && pixel && plain;
}

void puffs_use(bool how)
{
    wanted = how;
    if (!how)
        puff_count = breather_count = 0;
}

bool puffs_wanted(void)
{
    return wanted;
}

static float chance(void)
{
    static uint32_t last = 0x2545F491;
    last ^= last << 13;
    last ^= last >> 17;
    last ^= last << 5;
    return (float)(last >> 8) / 16777216.0f;
}

static float about(float size)
{
    return (chance() * 2.0f - 1.0f) * size;
}

static puff_t *new_puff(puff_kind_t kind, const float *place)
{
    if (puff_count == PUFFS)
        return NULL;
    puff_t *puff = &puffs[puff_count++];
    *puff = (puff_t){.kind = kind, .ground = place[1]};
    memcpy(puff->place, place, sizeof puff->place);
    return puff;
}

void puffs_hoof(const float *place, const float *way)
{
    float speed = hypotf(way[0], way[2]), fast = SDL_clamp((speed - LEAST_SPEED) / (FULL_SPEED - LEAST_SPEED), 0.0f, 1.0f);
    bool winter = effects_season() == SEASON_WINTER;
    if (!wanted || fast <= 0.0f)
        return;
    for (int i = 0; i < 2 + (int)(4.0f * fast); i++) {
        const float at[3] = {place[0] + about(0.10f), place[1] + 0.05f, place[2] + about(0.10f)};
        bool snow = winter && i % 3, lump = snow && chance() < 0.5f;
        puff_t *puff = new_puff(snow ? SNOW : DUST, at);
        if (!puff)
            return;
        float carried = lump ? 0.32f : 0.14f;
        puff->ground = place[1];
        puff->way[0] = way[0] * carried + about(0.5f);
        puff->way[2] = way[2] * carried + about(0.5f);
        puff->way[1] = (0.5f + 0.5f * fast) * (lump ? 1.4f + chance() * 1.3f : 0.3f + chance() * 0.45f);
        puff->falls = lump ? 7.0f : 0.2f;
        puff->drag = lump ? 0.4f : 1.9f;
        puff->life = lump ? 0.6f : 0.9f + chance() * 0.7f;
        puff->size = lump ? 0.026f : 0.13f;
        puff->grows = lump ? 0.0f : 0.55f;
        puff->alpha = lump ? 0.95f : (snow ? 0.55f : 0.42f) * (0.5f + 0.5f * fast);
    }
}

static void corner_of(const snow_mesh_t *mesh, uint32_t number, float *place)
{
    const float *from = (const float *)(mesh->vertices + ((int32_t)number + mesh->base) * (int32_t)mesh->stride), *m = mesh->world;
    for (int i = 0; i < 3; i++)
        place[i] = from[0] * m[i] + from[1] * m[4 + i] + from[2] * m[8 + i] + m[12 + i];
}

static void find_mouth(breather_t *who, const snow_mesh_t *mesh, uint32_t lowest, uint32_t vertices, const float *middle)
{
    float highest[3] = {0, -1e9f, 0}, bottom = 1e9f, furthest = -1e9f, place[3];
    for (uint32_t i = lowest; i < lowest + vertices; i++) {
        corner_of(mesh, i, place);
        bottom = SDL_min(bottom, place[1]);
        if (place[1] > highest[1])
            memcpy(highest, place, sizeof highest);
    }
    float ahead[2] = {highest[0] - middle[0], highest[2] - middle[2]};
    who->size = vertices;
    who->speaks = hypotf(ahead[0], ahead[1]) > HEAD_AHEAD;
    for (uint32_t i = lowest; i < lowest + vertices && who->speaks; i++) {
        corner_of(mesh, i, place);
        float on = (place[0] - middle[0]) * ahead[0] + (place[2] - middle[2]) * ahead[1];
        if (place[1] > bottom + 0.5f * (highest[1] - bottom) && on > furthest) {
            furthest = on;
            who->mouth = i;
        }
    }
    if (options.seconds && who->speaks) {
        corner_of(mesh, who->mouth, place);
        log_line("effects: a horse breathes at %.2f %.2f %.2f, its middle is %.2f %.2f %.2f", place[0], place[1], place[2], middle[0], middle[1], middle[2]);
    }
}

void puffs_breathe(const snow_mesh_t *mesh, uint32_t lowest, uint32_t vertices, int kind, const float *middle, const float *way, float seconds)
{
    static float ahead[3] = {0, 0, 1};
    bool horse = kind == KIND_HORSE;
    breather_t *who = NULL;
    if (!wanted || (!horse && kind != KIND_FACE) || effects_season() != SEASON_WINTER || hypotf(middle[0] - effects_scene.eye[0], middle[2] - effects_scene.eye[2]) > NEAR_ENOUGH)
        return;
    for (int i = 0; i < breather_count && !who; i++)
        who = breathers[i].vertices == mesh->vertices ? &breathers[i] : NULL;
    if (!who && breather_count == BREATHERS)
        return;
    if (!who) {
        who = &breathers[breather_count++];
        *who = (breather_t){.vertices = mesh->vertices, .phase = chance()};
    }
    if (horse && (!who->speaks || who->size != vertices))
        find_mouth(who, mesh, lowest, vertices, middle);
    if (horse && !who->speaks)
        return;
    float mouth[3], speed = hypotf(way[0], way[2]), wide = horse ? 1.0f : 0.55f;
    memcpy(mouth, middle, sizeof mouth);
    if (horse) {
        corner_of(mesh, who->mouth, mouth);
        float x = mouth[0] - middle[0], z = mouth[2] - middle[2], away = hypotf(x, z);
        ahead[0] = away > 0.0f ? x / away : 0.0f;
        ahead[2] = away > 0.0f ? z / away : 1.0f;
    } else {
        for (int i = 0; i < 3; i++)
            mouth[i] += ahead[i] * 0.12f;
        mouth[1] -= 0.05f;
    }
    who->phase = fmodf(who->phase + seconds * (0.28f + SDL_min(speed, 10.0f) * (horse ? 0.1f : 0.02f)), 1.0f);
    who->owed = who->phase < 0.4f ? SDL_min(who->owed + seconds * (horse ? 15.0f : 9.0f), 2.0f) : 0.0f;
    for (; who->owed >= 1.0f; who->owed -= 1.0f) {
        puff_t *puff = new_puff(SOFT, mouth);
        if (!puff)
            return;
        for (int i = 0; i < 3; i++)
            puff->way[i] = way[i] * 0.85f + ahead[i] * 0.55f * wide + about(0.08f);
        puff->way[1] -= 0.12f;
        puff->falls = -0.35f;
        puff->drag = 1.5f;
        puff->life = 0.9f + chance() * 0.5f;
        puff->size = 0.05f * wide;
        puff->grows = 0.2f * wide;
        puff->alpha = 0.34f;
    }
}

static void move(float seconds)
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

static SDL_GPUGraphicsPipeline *way_for(const surroundings_t *around)
{
    for (int i = 0; i < way_count; i++)
        if (ways[i].format == around->format && ways[i].samples == around->samples)
            return ways[i].pipeline;
    if (way_count == WAYS)
        return NULL;
    ways[way_count].format = around->format;
    ways[way_count].samples = around->samples;
    return ways[way_count++].pipeline = effects_floating(gpu, vertex, pixel, around);
}

void puffs_make_ready(const surroundings_t *around)
{
    way_for(around);
}

void puffs_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, strength_t strength, const surroundings_t *around)
{
    static const float shown_at[STRENGTHS] = {0.0f, 0.6f, 0.8f, 1.0f, 1.15f};
    static float last;
    static puffs_block_t block;
    const D3DMATRIX *view = &effects_scene.view;
    const ground_map_t *map = &effects_ground;
    float passed = effects_scene.seconds - last;
    last = effects_scene.seconds;
    move(SDL_clamp(passed, 0.0f, 0.1f));
    SDL_GPUGraphicsPipeline *pipeline = puff_count ? way_for(around) : NULL;
    if (!pipeline || !map->surface)
        return;
    block.to_clip = effects_scene.to_clip;
    memcpy(block.eye, effects_scene.eye, sizeof effects_scene.eye);
    for (int i = 0; i < 3; i++) {
        block.right[i] = view->m[i][0];
        block.up[i] = view->m[i][1];
    }
    block.above[0] = map->middle[0];
    block.above[1] = map->middle[1];
    block.above[2] = 0.5f / map->reach;
    for (int i = 0; i < puff_count; i++) {
        const puff_t *puff = &puffs[i];
        float part = puff->age / puff->life, shown = SDL_min(part / 0.12f, 1.0f) * (1.0f - part);
        memcpy(block.places[i], puff->place, sizeof puff->place);
        block.places[i][3] = puff->size;
        block.looks[i][0] = puff->ground;
        block.looks[i][3] = (float)puff->kind + SDL_clamp(shown * puff->alpha * shown_at[strength], 0.0f, 0.99f);
    }
    SDL_BindGPUGraphicsPipeline(pass, pipeline);
    SDL_BindGPUVertexSamplers(pass, 0, (SDL_GPUTextureSamplerBinding[]){{map->color, plain}, {map->surface, plain}}, 2);
    SDL_PushGPUVertexUniformData(commands, 0, &block, sizeof block);
    SDL_DrawGPUPrimitives(pass, 4, (Uint32)puff_count, 0, 0);
}
