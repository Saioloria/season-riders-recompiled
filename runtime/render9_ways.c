#define COBJMACROS
#include "render9_ways.h"

#include <string.h>

#include "display.h"
#include "log.h"
#include "options.h"
#include "packs.h"
#include "quality.h"

#pragma code_seg(".r9$m")

#define WAYS 768
#define SEATS 2048

typedef enum { WAY_WANTED, WAY_IN_WORK, WAY_READY } progress_t;

typedef struct {
    DWORD format, cull, tests, writes, compares, blends, from, to;
    UINT stride, samples;
    D3DPRIMITIVETYPE type;
    SDL_GPUTextureFormat kind;
    uint32_t depth;
    variant_t variant;
} recipe_t;

typedef struct {
    recipe_t recipe;
    SDL_GPUGraphicsPipeline *pipeline;
    SDL_AtomicInt progress;
} way_t;

static way_t ways[WAYS];
static int way_count;
static uint16_t slots[SEATS];
static int queue[WAYS];
static SDL_AtomicInt queued;
static SDL_Semaphore *more;
static SDL_GPUShader *vertex_shader, *pixel_shader;
static effect_shaders_t effect_shaders;
static SDL_GPUTextureFormat depth_kind;

SDL_GPUSampleCount ways_samples(UINT samples)
{
    return samples >= 8 ? SDL_GPU_SAMPLECOUNT_8 : samples >= 4 ? SDL_GPU_SAMPLECOUNT_4 : samples >= 2 ? SDL_GPU_SAMPLECOUNT_2 : SDL_GPU_SAMPLECOUNT_1;
}

static void lay_out(DWORD format, SDL_GPUVertexAttribute *places)
{
    uint32_t at = 0;
    bool on_screen = (format & D3DFVF_POSITION_MASK) == D3DFVF_XYZRHW, normal = format & D3DFVF_NORMAL, color = format & D3DFVF_DIFFUSE;
    int sets = (int)((format & D3DFVF_TEXCOUNT_MASK) >> D3DFVF_TEXCOUNT_SHIFT);
    if ((!on_screen && (format & D3DFVF_POSITION_MASK) != D3DFVF_XYZ) || sets > 4 || format & ~(DWORD)(D3DFVF_POSITION_MASK | D3DFVF_NORMAL | D3DFVF_DIFFUSE | D3DFVF_TEXCOUNT_MASK))
        render9_stop("vertices of format %08lX", format);
    places[0] = (SDL_GPUVertexAttribute){0, 0, on_screen ? SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4 : SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, at};
    at += on_screen ? 16 : 12;
    places[1] = (SDL_GPUVertexAttribute){1, normal ? 0u : 1u, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, normal ? at : 0};
    at += normal ? 12 : 0;
    places[2] = (SDL_GPUVertexAttribute){2, color ? 0u : 1u, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, color ? at : 0};
    at += color ? 4 : 0;
    for (int i = 0; i < 4; i++) {
        places[3 + i] = (SDL_GPUVertexAttribute){(Uint32)(3 + i), i < sets ? 0u : 1u, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, i < sets ? at : 0};
        at += i < sets ? 8 : 0;
    }
}

static SDL_GPUCompareOp compare_of(DWORD function)
{
    static const SDL_GPUCompareOp all[] = {SDL_GPU_COMPAREOP_ALWAYS, SDL_GPU_COMPAREOP_NEVER, SDL_GPU_COMPAREOP_LESS, SDL_GPU_COMPAREOP_EQUAL, SDL_GPU_COMPAREOP_LESS_OR_EQUAL,
                                           SDL_GPU_COMPAREOP_GREATER, SDL_GPU_COMPAREOP_NOT_EQUAL, SDL_GPU_COMPAREOP_GREATER_OR_EQUAL, SDL_GPU_COMPAREOP_ALWAYS};
    return all[function <= D3DCMP_ALWAYS ? function : 0];
}

static SDL_GPUBlendFactor factor_of(DWORD factor)
{
    switch (factor) {
    case D3DBLEND_ZERO: return SDL_GPU_BLENDFACTOR_ZERO;
    case D3DBLEND_ONE: return SDL_GPU_BLENDFACTOR_ONE;
    case D3DBLEND_SRCCOLOR: return SDL_GPU_BLENDFACTOR_SRC_COLOR;
    case D3DBLEND_INVSRCCOLOR: return SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_COLOR;
    case D3DBLEND_SRCALPHA: return SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    case D3DBLEND_INVSRCALPHA: return SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    case D3DBLEND_DESTCOLOR: return SDL_GPU_BLENDFACTOR_DST_COLOR;
    case D3DBLEND_INVDESTCOLOR: return SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_COLOR;
    }
    render9_stop("blending with %lu", factor);
}

static SDL_GPUGraphicsPipeline *make(const recipe_t *recipe)
{
    SDL_GPUVertexAttribute places[7];
    lay_out(recipe->format, places);
    const SDL_GPUVertexBufferDescription buffers[] = {{0, recipe->stride, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0}, {1, 16, SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0}};
    SDL_GPUBlendFactor from = factor_of(recipe->from), to = factor_of(recipe->to);
    SDL_GPUColorTargetDescription target = {.format = recipe->kind, .blend_state = {from, to, SDL_GPU_BLENDOP_ADD, from, to, SDL_GPU_BLENDOP_ADD, .enable_blend = recipe->blends != 0}};
    SDL_GPUGraphicsPipelineCreateInfo wanted = {
        .vertex_shader = recipe->variant ? effect_shaders.vertex : vertex_shader,
        .fragment_shader = recipe->variant == VARIANT_GROUND ? effect_shaders.ground : recipe->variant == VARIANT_WATER ? effect_shaders.water : recipe->variant ? effect_shaders.pixel : pixel_shader, .vertex_input_state = {buffers, 2, places, 7},
        .primitive_type = recipe->type == D3DPT_TRIANGLESTRIP ? SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP : SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
        .rasterizer_state = {.cull_mode = recipe->cull == D3DCULL_CCW ? SDL_GPU_CULLMODE_BACK : recipe->cull == D3DCULL_CW ? SDL_GPU_CULLMODE_FRONT : SDL_GPU_CULLMODE_NONE,
                             .front_face = SDL_GPU_FRONTFACE_CLOCKWISE, .enable_depth_clip = (recipe->format & D3DFVF_POSITION_MASK) != D3DFVF_XYZRHW},
        .multisample_state = {.sample_count = ways_samples(recipe->samples)},
        .depth_stencil_state = {.compare_op = compare_of(recipe->compares), .enable_depth_test = recipe->depth && recipe->tests, .enable_depth_write = recipe->depth && recipe->tests && recipe->writes},
        .target_info = {&target, 1, depth_kind, recipe->depth}};
    SDL_GPUColorTargetDescription maps[2] = {target, target};
    if (recipe->variant == VARIANT_ABOVE) {
        maps[0].format = maps[1].format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        wanted.fragment_shader = effect_shaders.above;
        wanted.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        wanted.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
        wanted.depth_stencil_state = (SDL_GPUDepthStencilState){.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL, .enable_depth_test = true, .enable_depth_write = true};
        wanted.target_info = (SDL_GPUGraphicsPipelineTargetInfo){maps, 2, SDL_GPU_TEXTUREFORMAT_D32_FLOAT, true};
    }
    SDL_GPUGraphicsPipeline *pipeline = SDL_CreateGPUGraphicsPipeline(render9_gpu, &wanted);
    if (!pipeline)
        render9_stop("no pipeline for format %08lX: %s", recipe->format, SDL_GetError());
    return pipeline;
}

static bool take(way_t *way)
{
    return SDL_CompareAndSwapAtomicInt(&way->progress, WAY_WANTED, WAY_IN_WORK);
}

static void finish(way_t *way)
{
    way->pipeline = make(&way->recipe);
    SDL_SetAtomicInt(&way->progress, WAY_READY);
}

static int SDLCALL work_ahead(void *unused)
{
    (void)unused;
    for (int next = 0;; next++) {
        SDL_WaitSemaphore(more);
        way_t *way = &ways[queue[next]];
        if (take(way))
            finish(way);
    }
    return 0;
}

static way_t *look_up(const recipe_t *recipe, bool *is_new)
{
    uint32_t parts[sizeof *recipe / sizeof(uint32_t)], slot = 2166136261u;
    memcpy(parts, recipe, sizeof parts);
    for (size_t i = 0; i < SDL_arraysize(parts); i++) {
        slot = (slot ^ parts[i]) * 2246822519u;
        slot ^= slot >> 15;
    }
    slot %= SEATS;
    while (slots[slot]) {
        way_t *way = &ways[slots[slot] - 1];
        if (!memcmp(&way->recipe, recipe, sizeof *recipe))
            return way;
        slot = (slot + 1) % SEATS;
    }
    if (way_count == WAYS)
        return NULL;
    way_t *way = &ways[way_count++];
    way->recipe = *recipe;
    SDL_SetAtomicInt(&way->progress, WAY_WANTED);
    slots[slot] = (uint16_t)way_count;
    *is_new = true;
    return way;
}

static void want(const recipe_t *recipe)
{
    bool is_new = false;
    way_t *way = more ? look_up(recipe, &is_new) : NULL;
    if (!way || !is_new)
        return;
    queue[SDL_AddAtomicInt(&queued, 1)] = (int)(way - ways);
    SDL_SignalSemaphore(more);
}

static void want_others(const recipe_t *recipe, bool ground, bool water, bool lit)
{
    RECT area = {0};
    display_area(&area);
    UINT smooth = 1u << quality_smooth_edges((int)area.right, (int)area.bottom);
    recipe_t other = *recipe;
    if (options.original)
        return;
    other.samples = recipe->samples > 1 ? 0 : smooth > 1 ? smooth : 0;
    want(&other);
    if (!lit || !effects_possible())
        return;
    other.samples = recipe->samples > 1 ? recipe->samples : other.samples;
    other.variant = ground ? VARIANT_GROUND : water ? VARIANT_WATER : VARIANT_WORLD;
    want(&other);
    other.variant = VARIANT_ABOVE;
    if (!ground)
        return;
    want(&other);
    effects_make_ready(&(surroundings_t){.format = other.kind, .depth = depth_kind, .samples = ways_samples(other.samples)});
}

SDL_GPUGraphicsPipeline *ways_find(const state_t *state, D3DPRIMITIVETYPE type, UINT stride, const picture_t *color, bool depth, variant_t variant)
{
    static way_t *last[VARIANTS];
    const DWORD *s = state->states;
    recipe_t recipe;
    memset(&recipe, 0, sizeof recipe);
    recipe = (recipe_t){state->format, s[D3DRS_CULLMODE], s[D3DRS_ZENABLE] != 0, s[D3DRS_ZWRITEENABLE] != 0, s[D3DRS_ZFUNC], s[D3DRS_ALPHABLENDENABLE] != 0, s[D3DRS_SRCBLEND], s[D3DRS_DESTBLEND],
                        stride, color->samples, type, color->kind, depth, variant};
    if (last[variant] && !memcmp(&last[variant]->recipe, &recipe, sizeof recipe))
        return last[variant]->pipeline;
    if (s[D3DRS_FILLMODE] != D3DFILL_SOLID || s[D3DRS_STENCILENABLE] || s[D3DRS_BLENDOP] != D3DBLENDOP_ADD || s[D3DRS_SEPARATEALPHABLENDENABLE])
        render9_stop("fill mode %lu, stencil %lu, blending %lu, own alpha %lu", s[D3DRS_FILLMODE], s[D3DRS_STENCILENABLE], s[D3DRS_BLENDOP], s[D3DRS_SEPARATEALPHABLENDENABLE]);
    bool is_new = false;
    way_t *way = look_up(&recipe, &is_new);
    if (!way)
        render9_stop("more than %d ways to draw", WAYS);
    if (take(way))
        finish(way);
    while (SDL_GetAtomicInt(&way->progress) != WAY_READY)
        SDL_DelayNS(100000);
    const bool water = state->stages[0][D3DTSS_COLOROP] == D3DTOP_BUMPENVMAP;
    const int kind = state->textures[0] ? state->textures[0]->picture->made_of : KIND_NONE;
    if (is_new && !variant)
        want_others(&recipe, state->shader != NULL, water, (state->format & D3DFVF_POSITION_MASK) == D3DFVF_XYZ && s[D3DRS_ZENABLE] && (s[D3DRS_LIGHTING] || water || kind == KIND_PLANT || kind == KIND_LAMP || kind == KIND_WINDOW));
    last[variant] = way;
    return way->pipeline;
}

bool ways_start(SDL_GPUShader *vertex, SDL_GPUShader *pixel, const effect_shaders_t *effects, SDL_GPUTextureFormat depth)
{
    vertex_shader = vertex;
    pixel_shader = pixel;
    effect_shaders = *effects;
    depth_kind = depth;
    more = SDL_CreateSemaphore(0);
    SDL_Thread *thread = more ? SDL_CreateThread(work_ahead, "shaders", NULL) : NULL;
    if (thread)
        SDL_DetachThread(thread);
    else
        more = NULL;
    return true;
}
