#include "effects_inner.h"

#include <math.h>
#include <string.h>

#include "effect_shaders.h"
#include "log.h"
#include "options.h"
#include "packs.h"

#pragma code_seg(".r9$m")

#define KNOWN 6144
#define HEADS 4096
#define PIPELINES 64
#define STEADY 4
#define FURTHEST 260.0f
#define NONE (-1)
#define SPOTS 64
#define LARGEST_SPOT 8.0f
#define GLASS_LEFT 0.10f
#define GLASS_RIGHT 0.86f
#define GLASS_TOP 0.10f
#define GLASS_BOTTOM 0.76f
#define ONE_LAMP 1.4f
#define KNOWN_LAMPS 512
#define KNOWN_CROWNS 1024
#define KNOWN_WATERS 32
#define WATER_LASTS 900

typedef enum { DRAW_SEEN, DRAW_FROM_SUN, DRAW_COVER } purpose_t;

typedef struct {
    D3DMATRIX space, world;
    float wind[4];
} thing_block_t;

typedef struct {
    thing_t thing;
    uint32_t hash;
    int next, age;
    unsigned seen;
    float middle[3], radius;
    bool measured, done;
} known_t;

typedef struct {
    uint32_t key;
    SDL_GPUGraphicsPipeline *pipeline;
} known_pipeline_t;

static SDL_GPUDevice *gpu;
static SDL_GPUShader *vertex, *pixel, *cover, *spot_vertex, *spot_pixel;
static SDL_GPUGraphicsPipeline *spot_pipeline;
static SDL_GPUSampler *plain;
static known_pipeline_t pipelines[PIPELINES];
static int pipeline_count;
static known_t known[KNOWN];
static int heads[HEADS], known_count;
static thing_t loose[KNOWN];
static int loose_count;
static bool active;

static const SDL_GPUColorTargetDescription surface_target = {.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
    .blend_state = {SDL_GPU_BLENDFACTOR_SRC_ALPHA, SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA, SDL_GPU_BLENDOP_ADD, SDL_GPU_BLENDFACTOR_ONE, SDL_GPU_BLENDFACTOR_ONE, SDL_GPU_BLENDOP_ADD, .enable_blend = true}};

bool things_start(SDL_GPUDevice *device)
{
    gpu = device;
    memset(heads, 0xFF, sizeof heads);
    vertex = SHADER(device, thing_vert, true, 0, 1);
    pixel = SHADER(device, thing_frag, false, 1, 1);
    cover = SHADER(device, cover_frag, false, 2, 1);
    spot_vertex = SHADER(device, spot_vert, true, 0, 1);
    spot_pixel = SHADER(device, spot_frag, false, 1, 1);
    if (!vertex || !pixel || !cover || !spot_vertex || !spot_pixel)
        return false;
    plain = SDL_CreateGPUSampler(gpu, &(SDL_GPUSamplerCreateInfo){.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE, .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE});
    spot_pipeline = SDL_CreateGPUGraphicsPipeline(gpu, &(SDL_GPUGraphicsPipelineCreateInfo){.vertex_shader = spot_vertex, .fragment_shader = spot_pixel, .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP,
                                                  .target_info = {.color_target_descriptions = &surface_target, .num_color_targets = 1}});
    return plain && spot_pipeline;
}

static uint32_t hash_of(const thing_t *c)
{
    uint32_t parts[8] = {(uint32_t)(uintptr_t)c->vertices, (uint32_t)(uintptr_t)c->indices, c->vertex_offset, c->first, (uint32_t)c->base, c->count};
    memcpy(&parts[6], &c->world.m[3][0], 4);
    memcpy(&parts[7], &c->world.m[3][2], 4);
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < SDL_arraysize(parts); i++) {
        hash = (hash ^ parts[i]) * 2246822519u;
        hash ^= hash >> 15;
    }
    return hash;
}

static bool is_same(const thing_t *a, const thing_t *b)
{
    return a->vertices == b->vertices && a->indices == b->indices && a->vertex_offset == b->vertex_offset && a->first == b->first && a->base == b->base && a->count == b->count &&
           !memcmp(&a->world, &b->world, sizeof a->world);
}

static struct {
    float place[3], sum[3], size;
    const SDL_GPUBuffer *from;
    int count;
} lamps_known[KNOWN_LAMPS];
static int lamp_count;

static crown_t crowns_known[KNOWN_CROWNS];
static int crown_count;

static void find_crown(const known_t *entry)
{
    const thing_t *c = &entry->thing;
    size_t set = 12 + (c->format & D3DFVF_NORMAL ? 12 : 0) + (c->format & D3DFVF_DIFFUSE ? 4 : 0);
    uint32_t each = c->strip ? 1 : 3, all = c->count > 2 ? (c->strip ? c->count - 2 : c->count / 3) : 0;
    for (int i = 0; i < crown_count; i++)
        if (crowns_known[i].hash == entry->hash && crowns_known[i].from == c->vertices)
            return;
    if (crown_count == KNOWN_CROWNS || !all || !(c->format & D3DFVF_TEXCOUNT_MASK))
        return;
    crown_t *crown = &crowns_known[crown_count++];
    *crown = (crown_t){.from = c->vertices, .picture = c->picture, .hash = entry->hash, .count = (int)SDL_clamp(all / 5, 1, CROWN_POINTS), .radius = entry->radius};
    memcpy(crown->middle, entry->middle, sizeof crown->middle);
    if (options.seconds && crown_count < 4)
        log_line("effects: a crown of %u corners at %.1f %.1f %.1f, %.1f wide", (unsigned)c->count, entry->middle[0], entry->middle[1], entry->middle[2], entry->radius);
    for (int i = 0; i < crown->count; i++) {
        uint32_t first = (uint32_t)(((uint64_t)i * 2 + 1) * all / ((uint64_t)crown->count * 2)) * each;
        float middle[3] = {0}, *point = crown->points[i];
        for (uint32_t n = first; n < first + 3; n++) {
            const uint8_t *corner = c->points + (size_t)((c->numbers ? (int32_t)c->numbers[c->first + n] + c->base : (int32_t)(c->first + n))) * c->stride;
            for (int k = 0; k < 3; k++)
                middle[k] += ((const float *)corner)[k] / 3.0f;
            for (int k = 0; k < 2; k++)
                point[3 + k] += ((const float *)(corner + set))[k] / 3.0f;
        }
        for (int k = 0; k < 3; k++)
            point[k] = c->world.m[3][k] + middle[0] * c->world.m[0][k] + middle[1] * c->world.m[1][k] + middle[2] * c->world.m[2][k];
    }
}

int things_crowns(const crown_t **crowns)
{
    *crowns = crowns_known;
    return crown_count;
}

static void find_lamps(const known_t *entry)
{
    const thing_t *c = &entry->thing;
    size_t set = 12 + (c->format & D3DFVF_NORMAL ? 12 : 0) + (c->format & D3DFVF_DIFFUSE ? 4 : 0);
    int before = lamp_count;
    for (uint32_t i = 0; i + 2 < c->count && c->format & D3DFVF_TEXCOUNT_MASK; i += c->strip ? 1 : 3) {
        float x = 0.0f, y = 0.0f, middle[3] = {0}, place[3];
        for (uint32_t n = i; n < i + 3; n++) {
            const uint8_t *corner = c->points + (size_t)((c->numbers ? (int32_t)c->numbers[c->first + n] + c->base : (int32_t)(c->first + n))) * c->stride;
            const float *point = (const float *)corner, *at = (const float *)(corner + set);
            x += at[0] / 3.0f;
            y += at[1] / 3.0f;
            for (int k = 0; k < 3; k++)
                middle[k] += point[k] / 3.0f;
        }
        x -= floorf(x);
        y -= floorf(y);
        if (x < GLASS_LEFT || x > GLASS_RIGHT || y < GLASS_TOP || y > GLASS_BOTTOM)
            continue;
        for (int k = 0; k < 3; k++)
            place[k] = c->world.m[3][k] + middle[0] * c->world.m[0][k] + middle[1] * c->world.m[1][k] + middle[2] * c->world.m[2][k];
        int lamp = 0;
        while (lamp < lamp_count && (fabsf(lamps_known[lamp].place[0] - place[0]) > ONE_LAMP || fabsf(lamps_known[lamp].place[1] - place[1]) > ONE_LAMP || fabsf(lamps_known[lamp].place[2] - place[2]) > ONE_LAMP))
            lamp++;
        if (lamp == KNOWN_LAMPS || (lamp < before && lamp < lamp_count))
            continue;
        if (lamp == lamp_count) {
            memset(&lamps_known[lamp_count], 0, sizeof lamps_known[0]);
            lamps_known[lamp_count++].from = c->vertices;
        }
        lamps_known[lamp].count++;
        for (int k = 0; k < 3; k++) {
            lamps_known[lamp].sum[k] += place[k];
            lamps_known[lamp].place[k] = lamps_known[lamp].sum[k] / (float)lamps_known[lamp].count;
            lamps_known[lamp].size = SDL_max(lamps_known[lamp].size, fabsf(lamps_known[lamp].place[k] - place[k]));
        }
    }
    for (int i = before; options.seconds && i < lamp_count; i++)
        log_line("effects: lamp %d at %.2f %.2f %.2f, %.2f wide", i, lamps_known[i].place[0], lamps_known[i].place[1], lamps_known[i].place[2], lamps_known[i].size);
    if (options.seconds && lamp_count > before)
        log_line("effects: %d lamps in one thing of %u corners, the first at %.1f %.1f %.1f", lamp_count - before, (unsigned)c->count, lamps_known[before].place[0], lamps_known[before].place[1], lamps_known[before].place[2]);
}

float lamp_fade(const lamp_t *lamps, int count, int number, int most, float furthest)
{
    float last = count > most ? lamps[most].away : furthest;
    return SDL_clamp((last - lamps[number].away) / (last * 0.2f), 0.0f, 1.0f);
}

int things_lamps(lamp_t *lamps, float furthest)
{
    int count = 0;
    for (int i = 0; i < lamp_count; i++) {
        const float *place = lamps_known[i].place;
        float way[3] = {place[0] - effects_scene.eye[0], place[1] - effects_scene.eye[1], place[2] - effects_scene.eye[2]}, distance = sqrtf(effects_dot(way, way));
        int at = count;
        if (distance > furthest)
            continue;
        for (; at > 0 && lamps[at - 1].away > distance; at--)
            if (at <= HALOS)
                lamps[at] = lamps[at - 1];
        if (at > HALOS)
            continue;
        lamps[at] = (lamp_t){.size = lamps_known[i].size, .away = distance};
        memcpy(lamps[at].place, place, sizeof lamps[at].place);
        count = SDL_min(count + 1, HALOS + 1);
    }
    for (int i = 0; i < SDL_min(count, HALOS); i++)
        lamps[i].strength = lamp_fade(lamps, count, i, HALOS, furthest);
    return count;
}

static void measure(known_t *entry)
{
    const thing_t *c = &entry->thing;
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
        largest = SDL_max(largest, effects_dot(row, row));
    }
    entry->radius = sqrtf(size * largest) / 2.0f;
    entry->measured = true;
    if (c->kind == KIND_LAMP)
        find_lamps(entry);
    if (c->kind == KIND_LEAF && effects_season() == SEASON_AUTUMN)
        find_crown(entry);
}

static known_t *find_known(const thing_t *thing, uint32_t hash)
{
    for (int i = heads[hash % HEADS]; i != NONE; i = known[i].next)
        if (known[i].hash == hash && known[i].thing.vertices && is_same(&known[i].thing, thing))
            return &known[i];
    return NULL;
}

void effects_add(const thing_t *thing)
{
    if (!active || !effects_scene.seen)
        return;
    if (thing->fixed) {
        uint32_t hash = hash_of(thing);
        known_t *entry = find_known(thing, hash);
        if (entry) {
            if (entry->seen != effects_scene.frame) {
                entry->age++;
                entry->done = false;
            }
            entry->seen = effects_scene.frame;
            entry->thing = *thing;
            return;
        }
        if (known_count < KNOWN) {
            known[known_count] = (known_t){.thing = *thing, .hash = hash, .next = heads[hash % HEADS], .age = 1, .seen = effects_scene.frame};
            heads[hash % HEADS] = known_count++;
            return;
        }
    }
    if (loose_count < KNOWN)
        loose[loose_count++] = *thing;
}

static bool is_whole_in_view(const known_t *entry)
{
    const float *p = entry->middle, r = entry->radius;
    float at[3];
    for (int i = 0; i < 3; i++)
        at[i] = p[0] * effects_scene.view.m[0][i] + p[1] * effects_scene.view.m[1][i] + p[2] * effects_scene.view.m[2][i] + effects_scene.view.m[3][i];
    float wide = effects_scene.projection.m[0][0], high = effects_scene.projection.m[1][1];
    return at[2] > r + 1.0f && fabsf(at[0]) * wide + r * sqrtf(1.0f + wide * wide) < at[2] && fabsf(at[1]) * high + r * sqrtf(1.0f + high * high) < at[2];
}

static bool is_kept(known_t *entry)
{
    if (!entry->thing.vertices)
        return false;
    if (entry->age >= STEADY && !entry->measured)
        measure(entry);
    if (entry->seen == effects_scene.frame || !effects_scene.seen)
        return true;
    float way[3] = {entry->middle[0] - effects_scene.eye[0], entry->middle[1] - effects_scene.eye[1], entry->middle[2] - effects_scene.eye[2]};
    return entry->age >= STEADY && sqrtf(effects_dot(way, way)) - entry->radius < FURTHEST && !is_whole_in_view(entry);
}

void things_frame(bool on)
{
    int kept = 0;
    memset(heads, 0xFF, sizeof heads);
    for (int i = 0; on && i < known_count; i++) {
        if (!is_kept(&known[i]))
            continue;
        known[kept] = known[i];
        known[kept].next = heads[known[kept].hash % HEADS];
        heads[known[kept].hash % HEADS] = kept;
        kept++;
    }
    known_count = kept;
    loose_count = 0;
    active = on;
}

void things_drawn(void)
{
    for (int i = 0; i < known_count; i++)
        known[i].done = true;
    loose_count = 0;
}

void effects_changed(const SDL_GPUBuffer *buffer)
{
    for (int i = 0; i < known_count; i++)
        if (known[i].thing.vertices == buffer || known[i].thing.indices == buffer)
            known[i].thing.vertices = NULL;
    int kept = 0;
    for (int i = 0; i < lamp_count; i++)
        if (lamps_known[i].from != buffer)
            lamps_known[kept++] = lamps_known[i];
    lamp_count = kept;
    kept = 0;
    for (int i = 0; i < crown_count; i++)
        if (crowns_known[i].from != buffer)
            crowns_known[kept++] = crowns_known[i];
    crown_count = kept;
}

void effects_forget(const SDL_GPUTexture *texture)
{
    for (int i = 0; i < known_count; i++)
        if (known[i].thing.picture.texture == texture)
            known[i].thing.vertices = NULL;
    int kept = 0;
    for (int i = 0; i < crown_count; i++)
        if (crowns_known[i].picture.texture != texture)
            crowns_known[kept++] = crowns_known[i];
    crown_count = kept;
}

static SDL_GPUGraphicsPipeline *thing_pipeline(const thing_t *c, purpose_t purpose)
{
    bool from_sun = purpose == DRAW_FROM_SUN;
    SDL_GPUCullMode cull = purpose != DRAW_SEEN ? SDL_GPU_CULLMODE_NONE : c->cull;
    uint32_t set = 12 + (c->format & D3DFVF_NORMAL ? 12 : 0) + (c->format & D3DFVF_DIFFUSE ? 4 : 0), key = c->stride | set << 8 | (uint32_t)c->strip << 16 | (uint32_t)cull << 17 | (uint32_t)purpose << 19;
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
    if (purpose == DRAW_COVER)
        target = (SDL_GPUGraphicsPipelineTargetInfo){.color_target_descriptions = &surface_target, .num_color_targets = 1};
    SDL_GPUGraphicsPipeline *made = SDL_CreateGPUGraphicsPipeline(gpu, &(SDL_GPUGraphicsPipelineCreateInfo){
        .vertex_shader = vertex, .fragment_shader = purpose == DRAW_COVER ? cover : pixel, .vertex_input_state = {buffers, has_set ? 1u : 2u, places, 2},
        .primitive_type = c->strip ? SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP : SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
        .rasterizer_state = {.cull_mode = cull, .front_face = SDL_GPU_FRONTFACE_CLOCKWISE, .enable_depth_clip = !from_sun, .enable_depth_bias = from_sun, .depth_bias_constant_factor = 1.0f, .depth_bias_slope_factor = 1.5f},
        .depth_stencil_state = {.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL, .enable_depth_test = purpose != DRAW_COVER, .enable_depth_write = purpose != DRAW_COVER}, .target_info = target});
    if (!made)
        log_line("effects: no pipeline for a thing: %s", SDL_GetError());
    pipelines[pipeline_count++] = (known_pipeline_t){key, made};
    return made;
}

static void draw_thing(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const thing_t *c, const D3DMATRIX *space, purpose_t purpose, SDL_GPUBuffer *nothing)
{
    SDL_GPUGraphicsPipeline *pipeline = thing_pipeline(c, purpose);
    if (!pipeline)
        return;
    thing_block_t block = {.space = *space, .world = c->world};
    effects_sway(c->kind, block.wind);
    const bool soft = c->kind == KIND_SAND || c->kind == KIND_EARTH;
    const float cut[8] = {c->limit, 0.01f / (2.0f * GROUND_DEEP), (c->water ? 60.0f : 0.7f) / (2.0f * GROUND_DEEP), 0.0f, 0.0f, soft ? 1.0f : 0.0f, soft ? 0.0f : 1.0f, 1.0f};
    SDL_BindGPUGraphicsPipeline(pass, pipeline);
    SDL_BindGPUVertexBuffers(pass, 0, (SDL_GPUBufferBinding[]){{c->vertices, c->vertex_offset}, {nothing, 0}}, 2);
    SDL_BindGPUFragmentSamplers(pass, 0, (SDL_GPUTextureSamplerBinding[]){c->picture, {effects_ground.depth, plain}}, purpose == DRAW_COVER ? 2 : 1);
    SDL_PushGPUVertexUniformData(commands, 0, &block, sizeof block);
    SDL_PushGPUFragmentUniformData(commands, 0, cut, sizeof cut);
    if (c->indices) {
        SDL_BindGPUIndexBuffer(pass, &(SDL_GPUBufferBinding){c->indices, c->index_offset}, SDL_GPU_INDEXELEMENTSIZE_16BIT);
        SDL_DrawGPUIndexedPrimitives(pass, c->count, 1, c->first, c->base, 0);
    } else {
        SDL_DrawGPUPrimitives(pass, c->count, 1, c->first, 0);
    }
}

static bool is_in_part(const known_t *entry, const D3DMATRIX *space, float reach)
{
    if (!entry->measured)
        return true;
    for (int i = 0; i < 2; i++) {
        float at = entry->middle[0] * space->m[0][i] + entry->middle[1] * space->m[1][i] + entry->middle[2] * space->m[2][i] + space->m[3][i];
        if (fabsf(at) > 1.0f + entry->radius / reach)
            return false;
    }
    return true;
}

static SDL_GPURenderPass *open_map(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *depth)
{
    return SDL_BeginGPURenderPass(commands, NULL, 0, &(SDL_GPUDepthStencilTargetInfo){.texture = depth, .clear_depth = 1.0f, .load_op = effects_scene.prepared ? SDL_GPU_LOADOP_LOAD : SDL_GPU_LOADOP_CLEAR,
                                  .store_op = SDL_GPU_STOREOP_STORE, .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE, .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE});
}

void things_seen(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *depth, UINT width, UINT height, SDL_GPUBuffer *nothing)
{
    SDL_GPURenderPass *pass = open_map(commands, depth);
    SDL_SetGPUViewport(pass, &(SDL_GPUViewport){0, 0, (float)width, (float)height, 0.0f, 1.0f});
    for (int i = 0; i < known_count; i++)
        if (known[i].thing.vertices && !known[i].done && known[i].seen == effects_scene.frame && !known[i].thing.water)
            draw_thing(commands, pass, &known[i].thing, &effects_scene.to_clip, DRAW_SEEN, nothing);
    for (int i = 0; i < loose_count; i++)
        if (!loose[i].water)
            draw_thing(commands, pass, &loose[i], &effects_scene.to_clip, DRAW_SEEN, nothing);
    SDL_EndGPURenderPass(pass);
}

void things_from_sun(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *depth, const sun_t *sun, SDL_GPUBuffer *nothing)
{
    SDL_GPURenderPass *pass = open_map(commands, depth);
    for (int part = 0; part < sun->parts; part++) {
        const D3DMATRIX *space = &sun->space[part];
        SDL_SetGPUViewport(pass, &(SDL_GPUViewport){(float)(part * sun->size), 0, (float)sun->size, (float)sun->size, 0.0f, 1.0f});
        SDL_SetGPUScissor(pass, &(SDL_Rect){part * sun->size, 0, sun->size, sun->size});
        for (int i = 0; i < known_count; i++)
            if (known[i].thing.vertices && !known[i].done && !known[i].thing.ground && !known[i].thing.water && is_in_part(&known[i], space, sun->reach[part]))
                draw_thing(commands, pass, &known[i].thing, space, DRAW_FROM_SUN, nothing);
        for (int i = 0; i < loose_count; i++)
            if (!loose[i].ground && !loose[i].water)
                draw_thing(commands, pass, &loose[i], space, DRAW_FROM_SUN, nothing);
    }
    SDL_EndGPURenderPass(pass);
}

void things_from_above(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *depth, const D3DMATRIX *space, float reach, UINT size, SDL_GPUBuffer *nothing)
{
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(commands, NULL, 0, &(SDL_GPUDepthStencilTargetInfo){.texture = depth, .clear_depth = 1.0f, .load_op = SDL_GPU_LOADOP_CLEAR, .store_op = SDL_GPU_STOREOP_STORE,
                                                     .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE, .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE});
    SDL_SetGPUViewport(pass, &(SDL_GPUViewport){0, 0, (float)size, (float)size, 0.0f, 1.0f});
    for (int i = 0; i < known_count; i++) {
        const thing_t *thing = &known[i].thing;
        bool of_tree = thing->kind == KIND_LEAF || thing->kind == KIND_TRUNK || thing->kind == KIND_BARK || thing->kind == KIND_LAMP;
        if (thing->vertices && !of_tree && is_in_part(&known[i], space, reach))
            draw_thing(commands, pass, thing, space, DRAW_FROM_SUN, nothing);
    }
    SDL_EndGPURenderPass(pass);
}

bool things_water(float *height)
{
    static struct {
        float middle[3], radius;
        unsigned seen;
    } waters[KNOWN_WATERS];
    static int count;
    int kept = 0;
    for (int i = 0; i < known_count; i++) {
        known_t *entry = &known[i];
        if (!entry->thing.vertices || !entry->thing.water || !entry->thing.points || entry->seen + 1 < effects_scene.frame)
            continue;
        if (!entry->measured)
            measure(entry);
        int at = 0;
        while (at < count && (fabsf(waters[at].middle[0] - entry->middle[0]) > 1.0f || fabsf(waters[at].middle[2] - entry->middle[2]) > 1.0f))
            at++;
        if (at == KNOWN_WATERS)
            continue;
        count = SDL_max(count, at + 1);
        memcpy(waters[at].middle, entry->middle, sizeof entry->middle);
        waters[at].radius = entry->radius;
        waters[at].seen = effects_scene.frame;
    }
    float nearest = 1e9f;
    for (int i = 0; i < count; i++) {
        if (effects_scene.frame - waters[i].seen > WATER_LASTS)
            continue;
        waters[kept] = waters[i];
        float distance = SDL_max(hypotf(waters[kept].middle[0] - effects_scene.eye[0], waters[kept].middle[2] - effects_scene.eye[2]) - waters[kept].radius * 0.8f, 0.0f);
        if (distance < nearest) {
            nearest = distance;
            *height = waters[kept].middle[1];
        }
        kept++;
    }
    count = kept;
    return count > 0;
}

void things_on_ground(SDL_GPUCommandBuffer *commands, const ground_map_t *map, SDL_GPUBuffer *nothing)
{
    static struct {
        D3DMATRIX space;
        float spots[SPOTS][4];
    } found;
    Uint32 count = 0;
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(commands, &(SDL_GPUColorTargetInfo){.texture = map->surface, .load_op = SDL_GPU_LOADOP_LOAD, .store_op = SDL_GPU_STOREOP_STORE}, 1, NULL);
    for (int i = 0; i < known_count; i++) {
        known_t *entry = &known[i];
        const thing_t *thing = &entry->thing;
        bool special = thing->kind == KIND_ITEM || thing->kind == KIND_COURSE;
        if (!thing->vertices || thing->ground || !thing->points)
            continue;
        if (!entry->measured)
            measure(entry);
        if (!is_in_part(entry, &map->space, map->reach))
            continue;
        if (special && count < SPOTS && entry->radius < LARGEST_SPOT) {
            memcpy(found.spots[count], entry->middle, sizeof entry->middle);
            found.spots[count++][3] = entry->radius + (thing->kind == KIND_ITEM ? 0.55f : 2.2f);
        } else if (!special && thing->limit < 2.0f / 255.0f) {
            draw_thing(commands, pass, thing, &map->space, DRAW_COVER, nothing);
        }
    }
    if (count) {
        const float cut[4] = {0.0f, -1.0f / (2.0f * GROUND_DEEP), 3.0f / (2.0f * GROUND_DEEP)};
        found.space = map->space;
        SDL_BindGPUGraphicsPipeline(pass, spot_pipeline);
        SDL_BindGPUFragmentSamplers(pass, 0, &(SDL_GPUTextureSamplerBinding){map->depth, plain}, 1);
        SDL_PushGPUVertexUniformData(commands, 0, &found, sizeof found);
        SDL_PushGPUFragmentUniformData(commands, 0, cut, sizeof cut);
        SDL_DrawGPUPrimitives(pass, 4, count, 0, 0);
    }
    SDL_EndGPURenderPass(pass);
}
