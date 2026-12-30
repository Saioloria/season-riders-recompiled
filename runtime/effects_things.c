#include "effects_inner.h"

#include <math.h>
#include <string.h>

#include "effect_shaders.h"
#include "log.h"

#pragma code_seg(".r9$m")

#define KNOWN 6144
#define HEADS 4096
#define PIPELINES 64
#define STEADY 4
#define FURTHEST 260.0f
#define NONE (-1)

typedef struct {
    D3DMATRIX to_clip;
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
static SDL_GPUShader *vertex, *pixel;
static known_pipeline_t pipelines[PIPELINES];
static int pipeline_count;
static known_t known[KNOWN];
static int heads[HEADS], known_count;
static thing_t loose[KNOWN];
static int loose_count;
static bool active;

bool things_start(SDL_GPUDevice *device)
{
    gpu = device;
    memset(heads, 0xFF, sizeof heads);
    vertex = SHADER(device, thing_vert, true, 0, 1);
    pixel = SHADER(device, thing_frag, false, 1, 1);
    return vertex && pixel;
}

static uint32_t hash_of(const thing_t *c)
{
    uint32_t parts[8] = {(uint32_t)(uintptr_t)c->vertices, (uint32_t)(uintptr_t)c->indices, c->vertex_offset, c->first, (uint32_t)c->base, c->count};
    memcpy(&parts[6], &c->world.m[3][0], 4);
    memcpy(&parts[7], &c->world.m[3][2], 4);
    return SDL_crc32(0, parts, sizeof parts);
}

static bool is_same(const thing_t *a, const thing_t *b)
{
    return a->vertices == b->vertices && a->indices == b->indices && a->vertex_offset == b->vertex_offset && a->first == b->first && a->base == b->base && a->count == b->count &&
           !memcmp(&a->world, &b->world, sizeof a->world);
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
}

void effects_forget(const SDL_GPUTexture *texture)
{
    for (int i = 0; i < known_count; i++)
        if (known[i].thing.picture.texture == texture)
            known[i].thing.vertices = NULL;
}

static SDL_GPUGraphicsPipeline *thing_pipeline(const thing_t *c, bool from_sun)
{
    SDL_GPUCullMode cull = from_sun ? SDL_GPU_CULLMODE_NONE : c->cull;
    uint32_t set = 12 + (c->format & D3DFVF_NORMAL ? 12 : 0) + (c->format & D3DFVF_DIFFUSE ? 4 : 0), key = c->stride | set << 8 | (uint32_t)c->strip << 16 | (uint32_t)cull << 17 | (uint32_t)from_sun << 19;
    bool has_set = (c->format & D3DFVF_TEXCOUNT_MASK) != 0;
    key |= (uint32_t)has_set << 21;
    for (int i = 0; i < pipeline_count; i++)
        if (pipelines[i].key == key)
            return pipelines[i].pipeline;
    if (pipeline_count == PIPELINES)
        return NULL;
    const SDL_GPUVertexBufferDescription buffers[] = {{0, c->stride, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0}, {1, 16, SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0}};
    const SDL_GPUVertexAttribute places[] = {{0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 0}, {3, has_set ? 0u : 1u, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, has_set ? set : 0}};
    SDL_GPUGraphicsPipeline *made = SDL_CreateGPUGraphicsPipeline(gpu, &(SDL_GPUGraphicsPipelineCreateInfo){
        .vertex_shader = vertex, .fragment_shader = pixel, .vertex_input_state = {buffers, has_set ? 1u : 2u, places, 2},
        .primitive_type = c->strip ? SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP : SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
        .rasterizer_state = {.cull_mode = cull, .front_face = SDL_GPU_FRONTFACE_CLOCKWISE, .enable_depth_clip = !from_sun, .enable_depth_bias = from_sun, .depth_bias_constant_factor = 1.0f, .depth_bias_slope_factor = 1.5f},
        .depth_stencil_state = {.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL, .enable_depth_test = true, .enable_depth_write = true},
        .target_info = {.depth_stencil_format = SDL_GPU_TEXTUREFORMAT_D32_FLOAT, .has_depth_stencil_target = true}});
    if (!made)
        log_line("effects: no pipeline for a thing: %s", SDL_GetError());
    pipelines[pipeline_count++] = (known_pipeline_t){key, made};
    return made;
}

static void draw_thing(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const thing_t *c, const D3DMATRIX *space, bool from_sun, SDL_GPUBuffer *nothing)
{
    SDL_GPUGraphicsPipeline *pipeline = thing_pipeline(c, from_sun);
    if (!pipeline)
        return;
    const thing_block_t block = {.to_clip = effects_times(&c->world, space)};
    const float cut[4] = {c->limit};
    SDL_BindGPUGraphicsPipeline(pass, pipeline);
    SDL_BindGPUVertexBuffers(pass, 0, (SDL_GPUBufferBinding[]){{c->vertices, c->vertex_offset}, {nothing, 0}}, 2);
    SDL_BindGPUFragmentSamplers(pass, 0, &c->picture, 1);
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
        if (known[i].thing.vertices && !known[i].done && known[i].seen == effects_scene.frame)
            draw_thing(commands, pass, &known[i].thing, &effects_scene.to_clip, false, nothing);
    for (int i = 0; i < loose_count; i++)
        draw_thing(commands, pass, &loose[i], &effects_scene.to_clip, false, nothing);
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
            if (known[i].thing.vertices && !known[i].done && !known[i].thing.ground && is_in_part(&known[i], space, sun->reach[part]))
                draw_thing(commands, pass, &known[i].thing, space, true, nothing);
        for (int i = 0; i < loose_count; i++)
            if (!loose[i].ground)
                draw_thing(commands, pass, &loose[i], space, true, nothing);
    }
    SDL_EndGPURenderPass(pass);
}
