#define TIMES 240
#define COBJMACROS
#include "render9_inner.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "display.h"
#include "draw_list.h"
#include "guest.h"
#include "log.h"
#include "packs.h"
#include "looks.h"
#include "options.h"
#include "quality.h"
#include "render9.h"
#include "scene_shaders.h"
#include "snow.h"
#include "window.h"

#pragma code_seg(".r9$m")

#define PIPELINES 256
#define SAMPLERS 64
#define CHUNK (8u << 20)
#define STREAM (4u << 20)
#define ON_SCREEN 1
#define HAS_COLOR 2
#define LIT 4
#define FOG 8
#define RANGED 16
#define CLIPPED 32
#define FRAMES_AHEAD 2
#define TURNS 3
#define KEPT 2
#define SPARE 64
#define IN_PLACE 0xFFFFFFFFu

typedef struct {
    float view[16], projection[16], normals[16], textures[4][16];
    float clip_plane[4], light_direction[4], light_diffuse[4], base[4], material_diffuse[4], fog[4], screen[4];
    int32_t flags[4], coordinates[4], transforms[4];
    float world[16];
} vertex_block_t;

typedef struct {
    float factor[4], fog_color[4], bump[4];
    int32_t color_stage[2][4], alpha_stage[2][4], options[4];
    float limits[4], mood[4], eye[4], haze[4], sun[4], tracks[4], kinds[STAGES], crown[4];
} pixel_block_t;

typedef enum { VARIANT_PLAIN, VARIANT_LOOK, VARIANT_MAP, VARIANT_WATER, VARIANT_GROUND } variant_t;

typedef struct {
    uint64_t key;
    SDL_GPUGraphicsPipeline *pipeline;
} known_pipeline_t;

typedef struct {
    uint32_t key;
    SDL_GPUSampler *sampler;
} known_sampler_t;

typedef struct {
    SDL_GPUGraphicsPipeline *pipeline, *plain, *map;
    SDL_GPUBuffer *vertices, *indices;
    SDL_GPUTextureSamplerBinding pictures[SAMPLED];
    SDL_GPUViewport viewport;
    SDL_Rect scissor;
    uint32_t vertex_offset, index_offset, vertex_block, pixel_block, first, count;
    int32_t base;
    int sways;
    bool blob, world;
} draw_t;

typedef struct {
    SDL_GPUTexture *color, *resolved, *depth, *from, *to;
    UINT width, height, from_width, from_height;
    SDL_GPUFilter filter;
    bool clears_color, clears_depth;
    SDL_FColor clear;
    float clear_depth;
    uint32_t first, count;
    const picture_t *picture;
} pass_t;

typedef struct {
    SDL_GPUTransferBuffer *buffer;
    uint8_t *data;
    uint32_t used, size;
} chunk_t;

typedef struct {
    SDL_GPUTransferBuffer *from;
    SDL_GPUTexture *texture;
    SDL_GPUBuffer *buffer;
    uint32_t at, level, width, height, target, size;
} upload_t;

typedef struct {
    void *at;
    uint32_t count, room;
} row_t;

typedef struct {
    SDL_GPUBuffer *buffer;
    uint32_t used, size;
} stream_t;

typedef SDL_GPUTexture *dead_texture_t;
typedef SDL_GPUBuffer *dead_buffer_t;

CRITICAL_SECTION render9_lock;
unsigned render9_frame = 1, render9_touched;
SDL_GPUDevice *render9_gpu;

static SDL_Window *window;
#define NO_DRAW UINT32_MAX

static device_t *current;
static SDL_GPUTextureFormat depth_kind = SDL_GPU_TEXTUREFORMAT_D24_UNORM_S8_UINT;
static SDL_GPUShader *vertex_shader, *pixel_shader, *look_vertex, *look_pixel, *map_pixel, *water_pixel, *ground_pixel;
static SDL_GPUTexture *white;
static SDL_GPUBuffer *nothing;
static known_pipeline_t pipelines[PIPELINES];
static known_sampler_t samplers[SAMPLERS];
static int pipeline_count, sampler_count;
static row_t draws, passes, uploads, vertex_blocks, pixel_blocks, dead_textures, dead_buffers, streams;
static bool open_pass;
static struct {
    row_t chunks;
    SDL_GPUFence *fence;
} turns[TURNS];
static int turn;
static vertex_block_t vertex_block;
static SDL_GPUTexture *tracks;
static SDL_GPUSampler *track_sampler;
static bool mood, tracked, without_looks, unfinished, measures;
static uint32_t grass_at = NO_DRAW;
static float frame_times[TIMES];
static int time_count;
static unsigned frames_shown;
static pixel_block_t pixel_block;

static void *row_add(row_t *row, size_t size)
{
    if (row->count == row->room) {
        row->room = row->room ? row->room * 2 : 64;
        row->at = realloc(row->at, row->room * size);
        if (!row->at)
            render9_stop("no memory for a frame");
    }
    void *entry = (char *)row->at + row->count++ * size;
    memset(entry, 0, size);
    return entry;
}

#define ADD(row, type) ((type *)row_add(&(row), sizeof(type)))
#define ALL(row, type, name) for (type *name = (type *)(row).at, *name##_end = name + (row).count; name < name##_end; name++)

static uint8_t *stage(uint32_t size, SDL_GPUTransferBuffer **buffer, uint32_t *at)
{
    ALL(turns[turn].chunks, chunk_t, chunk) {
        if (chunk->size - chunk->used < size)
            continue;
        if (!chunk->data)
            chunk->data = SDL_MapGPUTransferBuffer(render9_gpu, chunk->buffer, false);
        if (!chunk->data)
            render9_stop("no room to load into: %s", SDL_GetError());
        *buffer = chunk->buffer;
        *at = chunk->used;
        chunk->used += (size + 255u) & ~255u;
        chunk->used = SDL_min(chunk->used, chunk->size);
        return chunk->data + *at;
    }
    chunk_t *chunk = ADD(turns[turn].chunks, chunk_t);
    chunk->size = SDL_max(size, CHUNK);
    chunk->buffer = SDL_CreateGPUTransferBuffer(render9_gpu, &(SDL_GPUTransferBufferCreateInfo){.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = chunk->size});
    if (!chunk->buffer)
        render9_stop("no memory to load %u bytes: %s", (unsigned)chunk->size, SDL_GetError());
    return stage(size, buffer, at);
}

static void load_buffer(SDL_GPUBuffer *buffer, uint32_t target, const void *data, uint32_t size)
{
    upload_t upload = {.buffer = buffer, .target = target, .size = size};
    memcpy(stage(size, &upload.from, &upload.at), data, size);
    *ADD(uploads, upload_t) = upload;
}

static void load_level(SDL_GPUTexture *texture, const level_t *level, uint32_t number, const uint8_t *data)
{
    upload_t upload = {.texture = texture, .level = number, .width = level->width, .height = level->height};
    memcpy(stage(level->pitch * level->rows, &upload.from, &upload.at), data, level->pitch * level->rows);
    *ADD(uploads, upload_t) = upload;
}

static SDL_GPUBuffer *make_buffer(uint32_t size, SDL_GPUBufferUsageFlags usage)
{
    SDL_GPUBuffer *buffer = SDL_CreateGPUBuffer(render9_gpu, &(SDL_GPUBufferCreateInfo){.usage = usage, .size = size});
    if (!buffer)
        render9_stop("no memory for a buffer of %u bytes: %s", (unsigned)size, SDL_GetError());
    return buffer;
}

static SDL_GPUBuffer *stream(const void *data, uint32_t size, uint32_t *at)
{
    stream_t *found = NULL;
    ALL(streams, stream_t, entry)
        if (entry->size - entry->used >= size && !found)
            found = entry;
    if (!found) {
        found = ADD(streams, stream_t);
        found->size = SDL_max(size, STREAM);
        found->buffer = make_buffer(found->size, SDL_GPU_BUFFERUSAGE_VERTEX | SDL_GPU_BUFFERUSAGE_INDEX);
    }
    *at = found->used;
    found->used = SDL_min(found->used + ((size + 15u) & ~15u), found->size);
    load_buffer(found->buffer, *at, data, size);
    return found->buffer;
}

static SDL_GPUSampleCount sample_count(UINT samples)
{
    return samples >= 8 ? SDL_GPU_SAMPLECOUNT_8 : samples >= 4 ? SDL_GPU_SAMPLECOUNT_4 : samples >= 2 ? SDL_GPU_SAMPLECOUNT_2 : SDL_GPU_SAMPLECOUNT_1;
}

static SDL_GPUTexture *make_texture(const picture_t *picture, SDL_GPUTextureUsageFlags usage, UINT count)
{
    SDL_GPUTexture *texture = SDL_CreateGPUTexture(render9_gpu, &(SDL_GPUTextureCreateInfo){.type = SDL_GPU_TEXTURETYPE_2D, .format = picture->depth ? depth_kind : picture->kind, .usage = usage, .width = picture->width,
                                                   .height = picture->height, .layer_count_or_depth = 1, .num_levels = (Uint32)picture->count, .sample_count = sample_count(count)});
    if (!texture)
        render9_stop("no picture of %ux%u, format %u: %s", picture->width, picture->height, (unsigned)picture->format, SDL_GetError());
    return texture;
}

static void need_texture(picture_t *picture)
{
    if (picture->gpu)
        return;
    if (picture->depth) {
        picture->gpu = make_texture(picture, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, picture->samples);
    } else if (picture->target) {
        picture->gpu = make_texture(picture, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | (picture->samples > 1 ? 0 : SDL_GPU_TEXTUREUSAGE_SAMPLER), picture->samples);
        if (picture->samples > 1)
            picture->resolved = make_texture(picture, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, 1);
    } else {
        picture->gpu = make_texture(picture, SDL_GPU_TEXTUREUSAGE_SAMPLER, 1);
    }
}

static void bind_pictures(SDL_GPURenderPass *pass, const draw_t *draw, const draw_t *last)
{
    if (!last || memcmp(draw->pictures, last->pictures, sizeof draw->pictures))
        SDL_BindGPUFragmentSamplers(pass, 0, draw->pictures, SAMPLED);
}

static SDL_GPURenderPass *open_target(SDL_GPUCommandBuffer *commands, const pass_t *pass, bool again)
{
    bool clears_color = pass->clears_color && !again, clears_depth = pass->clears_depth && !again;
    SDL_GPUColorTargetInfo color = {.texture = pass->color, .clear_color = pass->clear, .load_op = clears_color ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD,
                                    .store_op = pass->resolved ? SDL_GPU_STOREOP_RESOLVE_AND_STORE : SDL_GPU_STOREOP_STORE, .resolve_texture = pass->resolved};
    SDL_GPUDepthStencilTargetInfo depth = {.texture = pass->depth, .clear_depth = pass->clear_depth, .load_op = clears_depth ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD,
                                           .store_op = SDL_GPU_STOREOP_STORE, .stencil_load_op = clears_depth ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD, .stencil_store_op = SDL_GPU_STOREOP_STORE};
    return SDL_BeginGPURenderPass(commands, &color, 1, pass->depth ? &depth : NULL);
}

static SDL_GPURenderPass *finish_world(SDL_GPUCommandBuffer *commands, const pass_t *pass, SDL_GPURenderPass *render)
{
    const picture_t *picture = pass->picture;
    if (looks_adds())
        looks_add_air(commands, render, white, picture->kind, sample_count(picture->samples), pass->depth ? depth_kind : 0);
    if (!looks_finishes())
        return render;
    SDL_EndGPURenderPass(render);
    looks_finish(commands, pass->resolved ? pass->resolved : pass->color, pass->resolved != NULL, picture->kind, pass->width, pass->height, white);
    render = open_target(commands, pass, true);
    looks_finish_draw(commands, render, picture->kind, sample_count(picture->samples), pass->depth ? depth_kind : 0);
    looks_bind(commands, render, white);
    return render;
}

static void run_draws(SDL_GPUCommandBuffer *commands, const pass_t *pass, uint32_t finish_at)
{
    SDL_GPURenderPass *render = open_target(commands, pass, false);
    const draw_t *last = NULL, *draw = (const draw_t *)draws.at + pass->first;
    looks_bind(commands, render, white);
    for (uint32_t i = 0; i < pass->count || i == finish_at; i++, draw++) {
        if (i == finish_at) {
            render = finish_world(commands, pass, render);
            last = NULL;
            if (i == pass->count)
                break;
        }
        if (draw->blob && !without_looks)
            continue;
        SDL_GPUGraphicsPipeline *pipeline = without_looks ? draw->plain : draw->pipeline;
        if (!last || pipeline != (without_looks ? last->plain : last->pipeline))
            SDL_BindGPUGraphicsPipeline(render, pipeline);
        if (!last || memcmp(&draw->viewport, &last->viewport, sizeof draw->viewport) || memcmp(&draw->scissor, &last->scissor, sizeof draw->scissor)) {
            SDL_SetGPUViewport(render, &draw->viewport);
            SDL_SetGPUScissor(render, &draw->scissor);
        }
        if (!last || draw->vertices != last->vertices || draw->vertex_offset != last->vertex_offset)
            SDL_BindGPUVertexBuffers(render, 0, (SDL_GPUBufferBinding[]){{draw->vertices, draw->vertex_offset}, {nothing, 0}}, 2);
        if (draw->indices && (!last || draw->indices != last->indices || draw->index_offset != last->index_offset))
            SDL_BindGPUIndexBuffer(render, &(SDL_GPUBufferBinding){draw->indices, draw->index_offset}, SDL_GPU_INDEXELEMENTSIZE_16BIT);
        bind_pictures(render, draw, last);
        if (!last || draw->vertex_block != last->vertex_block)
            SDL_PushGPUVertexUniformData(commands, 0, (const vertex_block_t *)vertex_blocks.at + draw->vertex_block, sizeof(vertex_block_t));
        if (!last || draw->sways != last->sways) {
            float wind[4];
            looks_sway(draw->sways, wind);
            SDL_PushGPUVertexUniformData(commands, 1, wind, sizeof wind);
        }
        if (!last || draw->pixel_block != last->pixel_block)
            SDL_PushGPUFragmentUniformData(commands, 0, (const pixel_block_t *)pixel_blocks.at + draw->pixel_block, sizeof(pixel_block_t));
        if (draw->indices)
            SDL_DrawGPUIndexedPrimitives(render, draw->count, 1, draw->first, draw->base, 0);
        else
            SDL_DrawGPUPrimitives(render, draw->count, 1, draw->first, 0);
        last = draw;
        if (pass->first + i == grass_at && !without_looks) {
            const vertex_block_t *vertex = (const vertex_block_t *)vertex_blocks.at + draw->vertex_block;
            const float fog[4] = {vertex->fog[0], vertex->fog[1], vertex->flags[0] & RANGED ? 1.0f : 0.0f, vertex->flags[0] & FOG ? 1.0f : 0.0f};
            looks_add_ground(commands, render, fog, ((const pixel_block_t *)pixel_blocks.at)[draw->pixel_block].fog_color, tracks ? tracks : white, pass->picture->kind, sample_count(pass->picture->samples), pass->depth ? depth_kind : 0);
            looks_bind(commands, render, white);
            last = NULL;
        }
    }
    SDL_EndGPURenderPass(render);
}

static void draw_ground(SDL_GPUCommandBuffer *commands)
{
    D3DMATRIX space;
    SDL_GPURenderPass *render = NULL;
    grass_at = NO_DRAW;
    ALL(draws, draw_t, draw) {
        if (!draw->map)
            continue;
        if (!render && !(render = looks_begin_ground(commands, &space)))
            return;
        if (grass_at == NO_DRAW)
            looks_bind(commands, render, white);
        grass_at = (uint32_t)(draw - (draw_t *)draws.at);
        vertex_block_t from_above = ((const vertex_block_t *)vertex_blocks.at)[draw->vertex_block];
        memcpy(from_above.projection, &space, sizeof from_above.projection);
        from_above.screen[0] = from_above.screen[1] = 0.0f;
        SDL_BindGPUGraphicsPipeline(render, draw->map);
        SDL_BindGPUVertexBuffers(render, 0, (SDL_GPUBufferBinding[]){{draw->vertices, draw->vertex_offset}, {nothing, 0}}, 2);
        bind_pictures(render, draw, NULL);
        SDL_PushGPUVertexUniformData(commands, 0, &from_above, sizeof from_above);
        SDL_PushGPUVertexUniformData(commands, 1, (float[4]){0}, 4 * sizeof(float));
        SDL_PushGPUFragmentUniformData(commands, 0, (const pixel_block_t *)pixel_blocks.at + draw->pixel_block, sizeof(pixel_block_t));
        if (draw->indices) {
            SDL_BindGPUIndexBuffer(render, &(SDL_GPUBufferBinding){draw->indices, draw->index_offset}, SDL_GPU_INDEXELEMENTSIZE_16BIT);
            SDL_DrawGPUIndexedPrimitives(render, draw->count, 1, draw->first, draw->base, 0);
        } else {
            SDL_DrawGPUPrimitives(render, draw->count, 1, draw->first, 0);
        }
    }
    if (!render)
        return;
    SDL_EndGPURenderPass(render);
    looks_clear_ground(commands, nothing);
}

static const pass_t *end_of_world(uint32_t *finish_at)
{
    const pass_t *found = NULL, *first = NULL;
    ALL(passes, pass_t, pass) {
        if (!pass->picture)
            continue;
        first = first ? first : pass;
        const draw_t *all = (const draw_t *)draws.at + pass->first;
        for (uint32_t i = 0; i < pass->count; i++)
            if (all[i].world) {
                found = pass;
                *finish_at = i + 1;
            }
    }
    if (!found && unfinished && first)
        *finish_at = 0;
    return found ? found : unfinished ? first : NULL;
}

static void run_uploads(SDL_GPUCommandBuffer *commands)
{
    ALL(turns[turn].chunks, chunk_t, chunk) {
        if (chunk->data)
            SDL_UnmapGPUTransferBuffer(render9_gpu, chunk->buffer);
        chunk->data = NULL;
    }
    if (!uploads.count)
        return;
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(commands);
    ALL(uploads, upload_t, upload) {
        if (upload->texture)
            SDL_UploadToGPUTexture(copy, &(SDL_GPUTextureTransferInfo){.transfer_buffer = upload->from, .offset = upload->at},
                                   &(SDL_GPUTextureRegion){.texture = upload->texture, .mip_level = upload->level, .w = upload->width, .h = upload->height, .d = 1}, false);
        else
            SDL_UploadToGPUBuffer(copy, &(SDL_GPUTransferBufferLocation){upload->from, upload->at}, &(SDL_GPUBufferRegion){upload->buffer, upload->target, upload->size}, false);
    }
    SDL_EndGPUCopyPass(copy);
    uploads.count = 0;
}

static void run_copy(SDL_GPUCommandBuffer *commands, const pass_t *pass)
{
    SDL_BlitGPUTexture(commands, &(SDL_GPUBlitInfo){.source = {.texture = pass->from, .w = pass->from_width, .h = pass->from_height},
                                                    .destination = {.texture = pass->to, .w = pass->width, .h = pass->height}, .load_op = SDL_GPU_LOADOP_DONT_CARE, .filter = pass->filter});
}

static SDL_GPUCommandBuffer *run_all(bool whole)
{
    uint32_t finish_at = NO_DRAW;
    const pass_t *finish = !without_looks && (looks_finishes() || looks_adds()) ? end_of_world(&finish_at) : NULL;
    SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(render9_gpu);
    if (!commands)
        render9_stop("no commands for the graphics card: %s", SDL_GetError());
    run_uploads(commands);
    if (!without_looks) {
        looks_prepare(commands, nothing);
        draw_ground(commands);
    }
    ALL(passes, pass_t, pass) {
        if (pass->from)
            run_copy(commands, pass);
        else
            run_draws(commands, pass, whole && pass == finish ? finish_at : NO_DRAW);
    }
    if (!without_looks)
        unfinished = finish && !whole;
    return commands;
}

bool render9_wants_kinds(void)
{
    return render9_active() && looks_on();
}

void render9_show_kinds(bool show)
{
    looks_show_kinds(show);
}

void render9_measure(bool on)
{
    if (on)
        time_count = 0;
    measures = on;
}

static int SDLCALL by_size(const void *left, const void *right)
{
    float a = *(const float *)left, b = *(const float *)right;
    return (a > b) - (a < b);
}

float render9_measured(void)
{
    SDL_qsort(frame_times, (size_t)time_count, sizeof frame_times[0], by_size);
    return time_count ? frame_times[time_count / 2] : 0.0f;
}

static void wait_for_turns(void)
{
    for (int i = 0; i < TURNS; i++)
        if (turns[i].fence)
            SDL_WaitForGPUFences(render9_gpu, true, &turns[i].fence, 1);
}

static void take_turn(SDL_GPUFence *fence)
{
    turns[turn].fence = fence;
    turn = (turn + 1) % TURNS;
    if (turns[turn].fence) {
        SDL_WaitForGPUFences(render9_gpu, true, &turns[turn].fence, 1);
        SDL_ReleaseGPUFence(render9_gpu, turns[turn].fence);
        turns[turn].fence = NULL;
    }
    row_t *chunks = &turns[turn].chunks;
    while (chunks->count > KEPT && !((chunk_t *)chunks->at)[chunks->count - 1].used)
        SDL_ReleaseGPUTransferBuffer(render9_gpu, ((chunk_t *)chunks->at)[--chunks->count].buffer);
    ALL(*chunks, chunk_t, chunk)
        chunk->used = 0;
}

static void forget_frame(void)
{
    ALL(dead_textures, dead_texture_t, texture)
        SDL_ReleaseGPUTexture(render9_gpu, *texture);
    ALL(dead_buffers, dead_buffer_t, buffer)
        SDL_ReleaseGPUBuffer(render9_gpu, *buffer);
    ALL(streams, stream_t, entry)
        entry->used = 0;
    row_t *const rows[] = {&draws, &passes, &uploads, &vertex_blocks, &pixel_blocks, &dead_textures, &dead_buffers};
    for (size_t i = 0; i < SDL_arraysize(rows); i++)
        rows[i]->count = 0;
    open_pass = false;
    render9_frame++;
}

static void next_frame(void);

static void flush(bool whole)
{
    static uint64_t spent;
    SDL_GPUCommandBuffer *commands = run_all(whole);
    if (measures)
        wait_for_turns();
    uint64_t before = SDL_GetTicksNS();
    SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(commands);
    if (!fence)
        render9_stop("the graphics card takes nothing more: %s", SDL_GetError());
    if (measures) {
        SDL_WaitForGPUFences(render9_gpu, true, &fence, 1);
        spent += SDL_GetTicksNS() - before;
        if (whole && time_count < TIMES)
            frame_times[time_count++] = (float)spent / 1e6f;
    }
    if (whole)
        spent = 0;
    take_turn(fence);
    forget_frame();
    if (current)
        current->stale = STALE_ALL;
}

void render9_flush(void)
{
    next_frame();
    flush(true);
    looks_frame();
}

static pass_t *pass_for(device_t *device)
{
    current = device;
    picture_t *color = device->target->picture, *depth = device->depth ? device->depth->picture : NULL;
    need_texture(color);
    if (depth)
        need_texture(depth);
    if (depth && depth->samples != color->samples)
        depth = NULL;
    pass_t *last = passes.count ? (pass_t *)passes.at + passes.count - 1 : NULL;
    if (open_pass && last && last->color == color->gpu && last->depth == (depth ? depth->gpu : NULL))
        return last;
    pass_t *pass = ADD(passes, pass_t);
    pass->color = color->gpu;
    pass->resolved = color->resolved;
    pass->depth = depth ? depth->gpu : NULL;
    pass->picture = color == device->back->picture ? color : NULL;
    pass->width = color->width;
    pass->height = color->height;
    pass->first = draws.count;
    color->used = render9_frame;
    open_pass = true;
    device->stale |= STALE_PIPELINE;
    return pass;
}

static SDL_FColor color_of(D3DCOLOR color)
{
    return (SDL_FColor){(float)(color >> 16 & 255) / 255.0f, (float)(color >> 8 & 255) / 255.0f, (float)(color & 255) / 255.0f, (float)(color >> 24) / 255.0f};
}

void render9_clear(device_t *device, DWORD flags, D3DCOLOR color, float depth, DWORD stencil)
{
    const D3DVIEWPORT9 *part = &device->state.viewport;
    pass_t *pass = pass_for(device);
    if (part->X || part->Y || part->Width < pass->width || part->Height < pass->height)
        render9_stop("only a part of %ux%u is cleared, %lux%lu", pass->width, pass->height, part->Width, part->Height);
    if (stencil)
        render9_stop("the stencil is cleared to %lu", stencil);
    if (pass->count) {
        open_pass = false;
        pass = pass_for(device);
    }
    if (flags & D3DCLEAR_TARGET) {
        pass->clears_color = true;
        pass->clear = color_of(color);
    }
    if (flags & D3DCLEAR_ZBUFFER) {
        pass->clears_depth = pass->depth != NULL;
        pass->clear_depth = depth;
    }
}

static D3DMATRIX times(const D3DMATRIX *a, const D3DMATRIX *b)
{
    D3DMATRIX result;
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            result.m[i][j] = a->m[i][0] * b->m[0][j] + a->m[i][1] * b->m[1][j] + a->m[i][2] * b->m[2][j] + a->m[i][3] * b->m[3][j];
    return result;
}

static void turn_normals(const D3DMATRIX *m, float *result)
{
    float c[3][3], size = 0.0f;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            c[i][j] = m->m[(i + 1) % 3][(j + 1) % 3] * m->m[(i + 2) % 3][(j + 2) % 3] - m->m[(i + 1) % 3][(j + 2) % 3] * m->m[(i + 2) % 3][(j + 1) % 3];
    for (int j = 0; j < 3; j++)
        size += m->m[0][j] * c[0][j];
    memset(result, 0, 16 * sizeof *result);
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            result[i * 4 + j] = size != 0.0f ? c[i][j] / size : 0.0f;
    result[15] = 1.0f;
}

static float as_float(DWORD value)
{
    float result;
    memcpy(&result, &value, sizeof result);
    return result;
}

static void set_four(float *to, float x, float y, float z, float w)
{
    to[0] = x;
    to[1] = y;
    to[2] = z;
    to[3] = w;
}

static void light_up(const state_t *state)
{
    const D3DVECTOR *d = &state->light.Direction;
    float turned[3], length = 0.0f;
    if (state->lit && state->light.Type != D3DLIGHT_DIRECTIONAL)
        render9_stop("a light of kind %d", (int)state->light.Type);
    for (int i = 0; i < 3; i++) {
        turned[i] = -(d->x * state->view.m[0][i] + d->y * state->view.m[1][i] + d->z * state->view.m[2][i]);
        length += turned[i] * turned[i];
    }
    length = length > 0.0f ? sqrtf(length) : 1.0f;
    set_four(vertex_block.light_direction, turned[0] / length, turned[1] / length, turned[2] / length, 0.0f);
    const D3DMATERIAL9 *m = &state->material;
    const D3DCOLORVALUE *own = &state->light.Ambient;
    SDL_FColor all = color_of(state->states[D3DRS_AMBIENT]);
    float on = state->lit ? 1.0f : 0.0f;
    set_four(vertex_block.light_diffuse, state->light.Diffuse.r * on, state->light.Diffuse.g * on, state->light.Diffuse.b * on, 0.0f);
    set_four(vertex_block.base, m->Emissive.r + m->Ambient.r * (all.r + own->r * on), m->Emissive.g + m->Ambient.g * (all.g + own->g * on), m->Emissive.b + m->Ambient.b * (all.b + own->b * on), 0.0f);
    set_four(vertex_block.material_diffuse, m->Diffuse.r, m->Diffuse.g, m->Diffuse.b, m->Diffuse.a);
}

static uint32_t new_vertex_block(const device_t *device)
{
    const state_t *state = &device->state;
    const picture_t *target = device->target->picture;
    bool on_screen = (state->format & D3DFVF_POSITION_MASK) == D3DFVF_XYZRHW, normal = state->format & D3DFVF_NORMAL;
    D3DMATRIX in_view = times(&state->world, &state->view);
    memcpy(vertex_block.view, &in_view, sizeof in_view);
    memcpy(vertex_block.world, &state->world, sizeof vertex_block.world);
    memcpy(vertex_block.projection, &state->projection, sizeof state->projection);
    if (state->states[D3DRS_LIGHTING] || (state->stages[0][D3DTSS_TEXCOORDINDEX] | state->stages[1][D3DTSS_TEXCOORDINDEX] | state->stages[2][D3DTSS_TEXCOORDINDEX] | state->stages[3][D3DTSS_TEXCOORDINDEX]) >> 16)
        turn_normals(&in_view, vertex_block.normals);
    memcpy(vertex_block.textures, state->matrices, sizeof vertex_block.textures);
    for (int i = 0; i < 4; i++) {
        vertex_block.clip_plane[i] = 0.0f;
        for (int j = 0; j < 4; j++)
            vertex_block.clip_plane[i] += state->world.m[i][j] * state->plane[j];
        vertex_block.coordinates[i] = (int32_t)state->stages[i][D3DTSS_TEXCOORDINDEX];
        vertex_block.transforms[i] = (int32_t)state->stages[i][D3DTSS_TEXTURETRANSFORMFLAGS];
    }
    light_up(state);
    set_four(vertex_block.fog, as_float(state->states[D3DRS_FOGSTART]), as_float(state->states[D3DRS_FOGEND]), 0.0f, 0.0f);
    float width = on_screen ? (float)target->width : (float)state->viewport.Width, height = on_screen ? (float)target->height : (float)state->viewport.Height;
    set_four(vertex_block.screen, 1.0f / width, -1.0f / height, 2.0f / width, 2.0f / height);
    int flags = (on_screen ? ON_SCREEN : 0) | (state->format & D3DFVF_DIFFUSE ? HAS_COLOR : 0) | (state->states[D3DRS_LIGHTING] && !on_screen ? LIT : 0);
    if (!normal && flags & LIT)
        vertex_block.light_diffuse[0] = vertex_block.light_diffuse[1] = vertex_block.light_diffuse[2] = 0.0f;
    if (state->states[D3DRS_FOGENABLE] && state->states[D3DRS_FOGTABLEMODE])
        render9_stop("fog for each pixel, mode %lu", state->states[D3DRS_FOGTABLEMODE]);
    if (state->states[D3DRS_FOGENABLE] && state->states[D3DRS_FOGVERTEXMODE] == D3DFOG_LINEAR)
        flags |= FOG | (state->states[D3DRS_RANGEFOGENABLE] ? RANGED : 0);
    vertex_block.flags[0] = flags | (state->states[D3DRS_CLIPPLANEENABLE] & 1 ? CLIPPED : 0);
    *ADD(vertex_blocks, vertex_block_t) = vertex_block;
    return vertex_blocks.count - 1;
}

static bool is_known(DWORD operation)
{
    return (operation >= D3DTOP_DISABLE && operation <= D3DTOP_ADD) || operation == D3DTOP_BUMPENVMAP;
}

static void find_eye(const D3DMATRIX *view, float *eye)
{
    for (int i = 0; i < 3; i++)
        eye[i] = -(view->m[3][0] * view->m[i][0] + view->m[3][1] * view->m[i][1] + view->m[3][2] * view->m[i][2]);
}

static bool is_world(const device_t *device)
{
    const state_t *state = &device->state;
    const picture_t *target = device->target->picture;
    return tracked && device->target == device->back && (state->format & D3DFVF_POSITION_MASK) != D3DFVF_XYZRHW && state->viewport.Width >= target->width && state->viewport.Height >= target->height &&
           state->projection.m[2][3] != 0.0f;
}

static void set_mood(const device_t *device)
{
    const state_t *state = &device->state;
    DWORD from = state->states[D3DRS_SRCBLEND], to = state->states[D3DRS_DESTBLEND];
    bool blends = state->states[D3DRS_ALPHABLENDENABLE], covers = !blends || (from == D3DBLEND_SRCALPHA && to == D3DBLEND_INVSRCALPHA), adds = blends && to == D3DBLEND_ONE;
    if (!mood || !is_world(device) || (!covers && !adds))
        return;
    set_four(pixel_block.mood, 1.0f, covers ? 0.55f : 0.0f, state->shader ? 1.0f : 0.0f, covers ? 1.0f : 0.0f);
    find_eye(&state->view, pixel_block.eye);
    pixel_block.eye[3] = 160.0f;
    set_four(pixel_block.haze, 0.70f, 0.77f, 0.86f, 0.0f);
    const D3DVECTOR *d = &state->light.Direction;
    float length = sqrtf(d->x * d->x + d->y * d->y + d->z * d->z);
    if (length > 0.0f && d->y < 0.0f)
        set_four(pixel_block.sun, -d->x / length, -d->y / length, -d->z / length, 0.0f);
    else
        set_four(pixel_block.sun, 0.45f, 0.77f, 0.45f, 0.0f);
    snow_middle(&pixel_block.tracks[0], &pixel_block.tracks[1]);
    pixel_block.tracks[2] = SNOW_SIZE;
    pixel_block.tracks[3] = 0.6f;
}

static void load_tracks(void)
{
    static const level_t whole = {.width = SNOW_CELLS, .height = SNOW_CELLS, .pitch = SNOW_CELLS, .rows = SNOW_CELLS};
    bool changed;
    const uint8_t *cells = snow_picture(&changed);
    if (!tracks)
        tracks = SDL_CreateGPUTexture(render9_gpu, &(SDL_GPUTextureCreateInfo){.type = SDL_GPU_TEXTURETYPE_2D, .format = SDL_GPU_TEXTUREFORMAT_R8_UNORM, .usage = SDL_GPU_TEXTUREUSAGE_SAMPLER, .width = SNOW_CELLS,
                                                                               .height = SNOW_CELLS, .layer_count_or_depth = 1, .num_levels = 1});
    if (tracks && changed)
        load_level(tracks, &whole, 0, cells);
}

static void next_frame(void)
{
    draw_list_frame();
    if (tracked)
        load_tracks();
    mood = mood_wanted();
    tracked = snow_wanted();
    frames_shown++;
}

static void follow_mesh(const device_t *device, D3DPRIMITIVETYPE type, UINT first, UINT count, bool indexed, INT base, UINT lowest, UINT vertices)
{
    const state_t *state = &device->state;
    static unsigned followed;
    if (!is_world(device) || !state->vertices || (indexed && !state->indices))
        return;
    if (followed != frames_shown) {
        float eye[3];
        followed = frames_shown;
        find_eye(&state->view, eye);
        snow_frame(eye);
    }
    const snow_mesh_t mesh = {.vertices = state->vertices->data + state->offset, .indices = indexed ? (const uint16_t *)state->indices->data : NULL, .world = &state->world.m[0][0], .stride = state->stride,
                              .first = first, .count = count, .base = base, .strip = type == D3DPT_TRIANGLESTRIP};
    if (state->shader)
        snow_ground(&mesh);
    else if (indexed)
        snow_figure(&mesh, lowest, vertices, state->textures[0] ? state->textures[0]->picture->made_of : KIND_NONE);
}

static uint32_t new_pixel_block(const device_t *device, material_t material, float cover, const float *crown)
{
    const state_t *state = &device->state;
    SDL_FColor factor = color_of(state->states[D3DRS_TEXTUREFACTOR]), fog = color_of(state->states[D3DRS_FOGCOLOR]);
    memset(&pixel_block, 0, sizeof pixel_block);
    memcpy(pixel_block.factor, &factor, sizeof factor);
    memcpy(pixel_block.fog_color, &fog, sizeof fog);
    for (int i = 0; i < 4; i++)
        pixel_block.bump[i] = as_float(state->stages[0][D3DTSS_BUMPENVMAT00 + i]);
    for (int i = 0; i < 2; i++) {
        const DWORD *stage = state->stages[i];
        if (!state->shader && (!is_known(stage[D3DTSS_COLOROP]) || !is_known(stage[D3DTSS_ALPHAOP])))
            render9_stop("stage %d mixes with %lu and %lu", i, stage[D3DTSS_COLOROP], stage[D3DTSS_ALPHAOP]);
        for (int k = 0; k < 3; k++) {
            pixel_block.color_stage[i][k] = (int32_t)stage[D3DTSS_COLOROP + k];
            pixel_block.alpha_stage[i][k] = (int32_t)stage[D3DTSS_ALPHAOP + k];
        }
        if (stage[D3DTSS_COLOROP] == D3DTOP_DISABLE)
            break;
    }
    if (!state->shader && state->stages[1][D3DTSS_COLOROP] != D3DTOP_DISABLE && state->stages[0][D3DTSS_COLOROP] != D3DTOP_DISABLE && state->stages[2][D3DTSS_COLOROP] != D3DTOP_DISABLE)
        render9_stop("more than two texture stages");
    for (int i = 0; i < STAGES; i++) {
        if (!state->textures[i])
            continue;
        pixel_block.options[1] |= 1 << i;
        if (state->textures[i]->picture->format == D3DFMT_X8R8G8B8)
            pixel_block.options[2] |= 1 << i;
    }
    pixel_block.options[0] = state->shader ? state->shader->kind : 0;
    if (state->states[D3DRS_ALPHATESTENABLE] && state->states[D3DRS_ALPHAFUNC] != D3DCMP_ALWAYS) {
        if (state->states[D3DRS_ALPHAFUNC] != D3DCMP_GREATEREQUAL)
            render9_stop("alpha is tested with %lu", state->states[D3DRS_ALPHAFUNC]);
        pixel_block.options[3] = 1;
        pixel_block.limits[0] = (float)(state->states[D3DRS_ALPHAREF] & 255);
    }
    pixel_block.limits[1] = 0.08f;
    set_mood(device);
    pixel_block.limits[2] = (float)material;
    pixel_block.limits[3] = cover;
    memcpy(pixel_block.crown, crown, sizeof pixel_block.crown);
    for (int i = 0; i < STAGES; i++)
        pixel_block.kinds[i] = material && state->textures[i] ? (float)(state->textures[i]->picture->made_of == KIND_SWAMP ? KIND_BARK : state->textures[i]->picture->made_of) : 0.0f;
    *ADD(pixel_blocks, pixel_block_t) = pixel_block;
    return pixel_blocks.count - 1;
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

static SDL_GPUCompareOp compare_of(DWORD function)
{
    static const SDL_GPUCompareOp all[] = {SDL_GPU_COMPAREOP_ALWAYS, SDL_GPU_COMPAREOP_NEVER, SDL_GPU_COMPAREOP_LESS, SDL_GPU_COMPAREOP_EQUAL, SDL_GPU_COMPAREOP_LESS_OR_EQUAL,
                                           SDL_GPU_COMPAREOP_GREATER, SDL_GPU_COMPAREOP_NOT_EQUAL, SDL_GPU_COMPAREOP_GREATER_OR_EQUAL, SDL_GPU_COMPAREOP_ALWAYS};
    return all[function <= D3DCMP_ALWAYS ? function : 0];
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

static SDL_GPUGraphicsPipeline *make_pipeline(const state_t *state, D3DPRIMITIVETYPE type, UINT stride, const picture_t *color, bool depth, variant_t look)
{
    SDL_GPUVertexAttribute places[7];
    lay_out(state->format, places);
    const DWORD *s = state->states;
    if (s[D3DRS_FILLMODE] != D3DFILL_SOLID || s[D3DRS_STENCILENABLE] || s[D3DRS_BLENDOP] != D3DBLENDOP_ADD || s[D3DRS_SEPARATEALPHABLENDENABLE])
        render9_stop("fill mode %lu, stencil %lu, blending %lu, own alpha %lu", s[D3DRS_FILLMODE], s[D3DRS_STENCILENABLE], s[D3DRS_BLENDOP], s[D3DRS_SEPARATEALPHABLENDENABLE]);
    const SDL_GPUVertexBufferDescription buffers[] = {{0, stride, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0}, {1, 16, SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0}};
    SDL_GPUBlendFactor from = factor_of(s[D3DRS_SRCBLEND]), to = factor_of(s[D3DRS_DESTBLEND]);
    SDL_GPUColorTargetDescription target = {.format = color->kind, .blend_state = {from, to, SDL_GPU_BLENDOP_ADD, from, to, SDL_GPU_BLENDOP_ADD, .enable_blend = s[D3DRS_ALPHABLENDENABLE] != 0}};
    SDL_GPUGraphicsPipelineCreateInfo wanted = {
        .vertex_shader = look ? look_vertex : vertex_shader, .fragment_shader = look == VARIANT_WATER ? water_pixel : look == VARIANT_GROUND ? ground_pixel : look ? look_pixel : pixel_shader, .vertex_input_state = {buffers, 2, places, 7},
        .primitive_type = type == D3DPT_TRIANGLESTRIP ? SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP : SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
        .rasterizer_state = {.cull_mode = s[D3DRS_CULLMODE] == D3DCULL_CCW ? SDL_GPU_CULLMODE_BACK : s[D3DRS_CULLMODE] == D3DCULL_CW ? SDL_GPU_CULLMODE_FRONT : SDL_GPU_CULLMODE_NONE,
                             .front_face = SDL_GPU_FRONTFACE_CLOCKWISE, .enable_depth_clip = (state->format & D3DFVF_POSITION_MASK) != D3DFVF_XYZRHW},
        .multisample_state = {.sample_count = sample_count(color->samples)},
        .depth_stencil_state = {.compare_op = compare_of(s[D3DRS_ZFUNC]), .enable_depth_test = depth && s[D3DRS_ZENABLE], .enable_depth_write = depth && s[D3DRS_ZENABLE] && s[D3DRS_ZWRITEENABLE]},
        .target_info = {&target, 1, depth_kind, depth}};
    SDL_GPUColorTargetDescription maps[2] = {target, target};
    if (look == VARIANT_MAP) {
        maps[0].format = maps[1].format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        wanted.fragment_shader = map_pixel;
        wanted.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        wanted.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
        wanted.depth_stencil_state = (SDL_GPUDepthStencilState){.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL, .enable_depth_test = true, .enable_depth_write = true};
        wanted.target_info = (SDL_GPUGraphicsPipelineTargetInfo){maps, 2, SDL_GPU_TEXTUREFORMAT_D32_FLOAT, true};
    }
    SDL_GPUGraphicsPipeline *pipeline = SDL_CreateGPUGraphicsPipeline(render9_gpu, &wanted);
    if (!pipeline)
        render9_stop("no pipeline for format %08lX: %s", state->format, SDL_GetError());
    return pipeline;
}

static SDL_GPUGraphicsPipeline *pipeline_for(const device_t *device, D3DPRIMITIVETYPE type, UINT stride, bool depth, variant_t look)
{
    const state_t *state = &device->state;
    const DWORD *s = state->states;
    const picture_t *color = device->target->picture;
    uint64_t key = (uint64_t)(state->format & 0xFFFF) | (uint64_t)(stride & 255) << 16 | (uint64_t)(type & 7) << 24 | (uint64_t)(s[D3DRS_CULLMODE] & 3) << 27 | (uint64_t)(s[D3DRS_ZENABLE] != 0) << 29 |
                   (uint64_t)(s[D3DRS_ZWRITEENABLE] != 0) << 30 | (uint64_t)(s[D3DRS_ZFUNC] & 15) << 31 | (uint64_t)(s[D3DRS_ALPHABLENDENABLE] != 0) << 35 | (uint64_t)(s[D3DRS_SRCBLEND] & 15) << 36 |
                   (uint64_t)(s[D3DRS_DESTBLEND] & 15) << 40 | (uint64_t)(color->samples & 15) << 44 | (uint64_t)depth << 48 | (uint64_t)(color->kind & 255) << 49 | (uint64_t)(s[D3DRS_FILLMODE] & 3) << 57 | (uint64_t)look << 59;
    static int last;
    if (last < pipeline_count && pipelines[last].key == key)
        return pipelines[last].pipeline;
    for (int i = 0; i < pipeline_count; i++) {
        if (pipelines[i].key != key)
            continue;
        last = i;
        return pipelines[i].pipeline;
    }
    if (pipeline_count == PIPELINES)
        render9_stop("more than %d ways to draw", PIPELINES);
    last = pipeline_count++;
    pipelines[last] = (known_pipeline_t){key, make_pipeline(state, type, stride, color, depth, look)};
    return pipelines[last].pipeline;
}

static SDL_GPUSamplerAddressMode address_of(DWORD mode)
{
    if (mode != D3DTADDRESS_WRAP && mode != D3DTADDRESS_CLAMP && mode != D3DTADDRESS_MIRROR)
        render9_stop("a texture goes on with mode %lu", mode);
    return mode == D3DTADDRESS_WRAP ? SDL_GPU_SAMPLERADDRESSMODE_REPEAT : mode == D3DTADDRESS_MIRROR ? SDL_GPU_SAMPLERADDRESSMODE_MIRRORED_REPEAT : SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
}

static SDL_GPUSampler *sampler_for(const DWORD *s)
{
    uint32_t key = (s[D3DSAMP_ADDRESSU] & 7) | (s[D3DSAMP_ADDRESSV] & 7) << 3 | (s[D3DSAMP_MAGFILTER] & 3) << 6 | (s[D3DSAMP_MINFILTER] & 3) << 8 | (s[D3DSAMP_MIPFILTER] & 3) << 10 | (s[D3DSAMP_MAXANISOTROPY] & 31) << 12;
    for (int i = 0; i < sampler_count; i++)
        if (samplers[i].key == key)
            return samplers[i].sampler;
    if (sampler_count == SAMPLERS)
        render9_stop("more than %d ways to read a texture", SAMPLERS);
    bool sharp = s[D3DSAMP_MINFILTER] == D3DTEXF_ANISOTROPIC && s[D3DSAMP_MAXANISOTROPY] > 1;
    SDL_GPUSampler *sampler = SDL_CreateGPUSampler(render9_gpu, &(SDL_GPUSamplerCreateInfo){
        .min_filter = s[D3DSAMP_MINFILTER] >= D3DTEXF_LINEAR ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST, .mag_filter = s[D3DSAMP_MAGFILTER] >= D3DTEXF_LINEAR ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST,
        .mipmap_mode = s[D3DSAMP_MIPFILTER] >= D3DTEXF_LINEAR ? SDL_GPU_SAMPLERMIPMAPMODE_LINEAR : SDL_GPU_SAMPLERMIPMAPMODE_NEAREST,
        .address_mode_u = address_of(s[D3DSAMP_ADDRESSU]), .address_mode_v = address_of(s[D3DSAMP_ADDRESSV]), .address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_REPEAT,
        .max_anisotropy = sharp ? (float)s[D3DSAMP_MAXANISOTROPY] : 1.0f, .enable_anisotropy = sharp, .max_lod = s[D3DSAMP_MIPFILTER] ? 1000.0f : 0.0f});
    if (!sampler)
        render9_stop("no sampler: %s", SDL_GetError());
    samplers[sampler_count++] = (known_sampler_t){key, sampler};
    return sampler;
}

static bool must_wait(const state_t *state)
{
    for (int i = 0; i < STAGES; i++) {
        const picture_t *picture = state->textures[i] ? state->textures[i]->picture : NULL;
        if (picture && picture->stale && picture->used == render9_frame)
            return true;
    }
    return false;
}

static void use_pictures(const state_t *state, SDL_GPUTextureSamplerBinding *bindings, unsigned stale)
{
    for (int i = 0; i < STAGES; i++) {
        picture_t *picture = state->textures[i] ? state->textures[i]->picture : NULL;
        if (stale & STALE_SAMPLERS)
            bindings[i].sampler = sampler_for(state->samplers[i]);
        bindings[i].texture = white;
        if (!picture)
            continue;
        need_texture(picture);
        for (int k = 0; k < picture->count && picture->stale; k++) {
            if (!picture->levels[k].dirty)
                continue;
            load_level(picture->gpu, &picture->levels[k], (uint32_t)k, picture->levels[k].data);
            picture->levels[k].dirty = false;
        }
        picture->stale = false;
        picture->used = render9_frame;
        bindings[i].texture = picture->resolved ? picture->resolved : picture->gpu;
    }
}

static SDL_GPUBuffer *use_buffer(buffer_t *buffer, uint32_t first, uint32_t size, uint32_t *copied)
{
    bool stale = buffer->first < buffer->end, used = buffer->used == render9_frame;
    *copied = IN_PLACE;
    if (stale && used && first < buffer->end && first + size > buffer->first)
        return stream(buffer->data + first, size, copied);
    if (!buffer->gpu) {
        buffer->gpu = make_buffer(buffer->size + SPARE, buffer->index ? SDL_GPU_BUFFERUSAGE_INDEX : SDL_GPU_BUFFERUSAGE_VERTEX);
        buffer->first = 0;
        buffer->end = buffer->size;
        stale = true;
    }
    if (stale && !used) {
        uint32_t from = buffer->first & ~3u, end = SDL_min((buffer->end + 3u) & ~3u, buffer->size);
        load_buffer(buffer->gpu, from, buffer->data + from, end - from);
        looks_changed(buffer->gpu);
        buffer->first = buffer->size;
        buffer->end = 0;
    }
    buffer->used = render9_frame;
    return buffer->gpu;
}

static void leave_out(const char *what, uint32_t end, uint32_t size)
{
    static int told;
    if (told++ < 5)
        log_line("our renderer leaves out a call, its %s end at %u of %u", what, (unsigned)end, (unsigned)size);
}

static bool material_of(const device_t *device, material_t *material)
{
    const state_t *state = &device->state;
    const picture_t *target = device->target->picture;
    const DWORD *s = state->states;
    const D3DVECTOR *light = &state->light.Direction;
    SDL_FColor sky = color_of(s[D3DRS_FOGCOLOR]);
    material_t before = *material;
    bool water = state->stages[0][D3DTSS_COLOROP] == D3DTOP_BUMPENVMAP, lamp = state->textures[0] && state->textures[0]->picture->made_of == KIND_LAMP;
    *material = MATERIAL_NONE;
    if (water && looks_on())
        looks_water(state->world.m[3][1]);
    if (!looks_on() || device->target != device->back || (state->format & D3DFVF_POSITION_MASK) != D3DFVF_XYZ || state->viewport.Width < target->width || state->viewport.Height < target->height ||
        state->projection.m[2][3] == 0.0f || (!lamp && (!s[D3DRS_LIGHTING] || !state->lit)) || !s[D3DRS_ZENABLE] || (water && !looks_waves()) || light->y >= 0.0f)
        return before != *material;
    if ((s[D3DRS_ALPHABLENDENABLE] && (s[D3DRS_SRCBLEND] != D3DBLEND_SRCALPHA || s[D3DRS_DESTBLEND] != D3DBLEND_INVSRCALPHA)) || !looks_view(&state->view, &state->projection, light, &sky.r, target->width, target->height))
        return before != *material;
    *material = water ? MATERIAL_WATER : state->shader ? MATERIAL_GROUND : s[D3DRS_ALPHATESTENABLE] && (s[D3DRS_ALPHAREF] & 255) > 1 ? MATERIAL_LEAVES : MATERIAL_SOLID;
    return before != *material;
}

static bool is_blob(const state_t *state)
{
    static const uint32_t sums[] = {0xB9F440D5, 0x2BF0E685, 0x5DF32EAE};
    if (!state->textures[0] || state->textures[0]->picture->width > 1024)
        return false;
    uint32_t sum = draw_list_sum(state->textures[0]->picture);
    return sum == sums[0] || sum == sums[1] || sum == sums[2];
}

static const float *tint_of(picture_t *picture)
{
    int number = 0;
    double sum[4] = {0};
    while (number + 1 < picture->count && picture->levels[number].width > 64)
        number++;
    const level_t *level = &picture->levels[number];
    if (picture->tint[3] > 0.0f)
        return picture->tint;
    if (!level->data || (picture->format != D3DFMT_DXT1 && picture->format != D3DFMT_DXT3 && picture->format != D3DFMT_DXT5))
        return NULL;
    UINT size = picture->format == D3DFMT_DXT1 ? 8 : 16;
    for (UINT y = 0; y < (level->height + 3) / 4; y++)
        for (UINT x = 0; x < (level->width + 3) / 4; x++) {
            const uint8_t *cell = level->data + y * level->pitch + x * size, *part = cell + size - 8;
            uint32_t ends[2] = {part[0] | part[1] << 8, part[2] | part[3] << 8}, choices = part[4] | part[5] << 8 | part[6] << 16 | (uint32_t)part[7] << 24;
            for (int i = 0; i < 16; i++) {
                uint32_t choice = choices >> i * 2 & 3;
                double second = choice < 2 ? choice : size == 8 && ends[0] <= ends[1] ? 0.5 : choice == 2 ? 1.0 / 3.0 : 2.0 / 3.0;
                double solid = size == 8 ? !(choice == 3 && ends[0] <= ends[1]) : picture->format == D3DFMT_DXT3 ? (cell[i / 2] >> i % 2 * 4 & 15) / 15.0 : 1.0;
                static const int shifts[3] = {11, 5, 0}, most[3] = {31, 63, 31};
                for (int k = 0; k < 3; k++)
                    sum[k] += solid * ((1.0 - second) * (ends[0] >> shifts[k] & (uint32_t)most[k]) + second * (ends[1] >> shifts[k] & (uint32_t)most[k])) / most[k];
                sum[3] += solid;
            }
        }
    for (int k = 0; k < 3; k++)
        picture->tint[k] = sum[3] > 0.0 ? (float)(sum[k] / sum[3]) : 0.0f;
    picture->tint[3] = 1.0f;
    if (options.seconds)
        log_line("looks: leaves of %ux%u are %.2f %.2f %.2f", picture->width, picture->height, picture->tint[0], picture->tint[1], picture->tint[2]);
    return picture->tint;
}

static caster_t caster_of(const state_t *state, const draw_t *draw, D3DPRIMITIVETYPE type, UINT stride, const void *data)
{
    const DWORD *s = state->states;
    return (caster_t){.vertices = draw->vertices, .indices = draw->indices, .vertex_offset = draw->vertex_offset, .index_offset = draw->index_offset, .first = draw->first, .count = draw->count, .stride = stride,
                      .base = draw->base, .format = state->format, .world = state->world, .strip = type == D3DPT_TRIANGLESTRIP, .ground = state->shader != NULL,
                      .cull = s[D3DRS_CULLMODE] == D3DCULL_CCW ? SDL_GPU_CULLMODE_BACK : s[D3DRS_CULLMODE] == D3DCULL_CW ? SDL_GPU_CULLMODE_FRONT : SDL_GPU_CULLMODE_NONE,
                      .limit = !state->shader && s[D3DRS_ALPHATESTENABLE] ? (float)(s[D3DRS_ALPHAREF] & 255) / 255.0f : 0.0f, .points = data ? NULL : state->vertices->data + state->offset, .kind = state->textures[0] ? state->textures[0]->picture->made_of : 0,
                      .tint = state->textures[0] && state->textures[0]->picture->made_of == KIND_LEAF ? tint_of(state->textures[0]->picture) : NULL,
                      .numbers = draw->indices ? (const uint16_t *)state->indices->data : NULL,
                      .fixed = !data && draw->vertices == state->vertices->gpu && (!draw->indices || draw->indices == state->indices->gpu)};
}

void render9_draw(device_t *device, D3DPRIMITIVETYPE type, UINT first, UINT primitives, bool indexed, INT base, UINT lowest, UINT vertices, const void *data, UINT stride)
{
    static uint32_t vertex_number, pixel_number;
    static unsigned touched;
    static draw_t draw;
    state_t *state = &device->state;
    if (type != D3DPT_TRIANGLELIST && type != D3DPT_TRIANGLESTRIP)
        render9_stop("primitives of kind %d", (int)type);
    if (!primitives)
        return;
    if (touched != render9_touched) {
        touched = render9_touched;
        device->stale |= STALE_PICTURES;
    }
    if (device->stale & (STALE_SAMPLERS | STALE_PICTURES) && must_wait(state))
        flush(false);
    pass_t *pass = pass_for(device);
    UINT count = type == D3DPT_TRIANGLESTRIP ? primitives + 2 : primitives * 3, width = data ? stride : state->stride;
    uint32_t copied;
    draw.indices = NULL;
    draw.first = first;
    draw.base = base;
    draw.index_offset = 0;
    if (data) {
        draw.vertices = stream(data, count * stride, &draw.vertex_offset);
        draw.first = 0;
    } else {
        uint32_t low = state->offset + (indexed ? (uint32_t)(base + (INT)lowest) : first) * width, size = (indexed ? vertices : count) * width;
        if (!state->vertices || low + size > state->vertices->size) {
            leave_out("vertices", low + size, state->vertices ? state->vertices->size : 0);
            return;
        }
        draw.vertices = use_buffer(state->vertices, low, size, &copied);
        draw.vertex_offset = copied == IN_PLACE ? state->offset : copied;
        if (copied != IN_PLACE && indexed)
            draw.base = -(INT)lowest;
        else if (copied != IN_PLACE)
            draw.first = 0;
    }
    if (indexed) {
        if (!state->indices || (first + count) * 2 > state->indices->size) {
            leave_out("indices", (first + count) * 2, state->indices ? state->indices->size : 0);
            return;
        }
        draw.indices = use_buffer(state->indices, first * 2, count * 2, &copied);
        draw.index_offset = copied == IN_PLACE ? 0 : copied;
        draw.first = copied == IN_PLACE ? first : 0;
    }
    draw.count = count;
    draw_list_add(device, type, count, indexed, data != NULL);
    if (tracked && !data)
        follow_mesh(device, type, first, count, indexed, base, lowest, vertices);
    if (device->stale & (STALE_VERTEX | STALE_PIPELINE))
        vertex_number = new_vertex_block(device);
    static material_t material;
    if (looks_on() || material)
        device->stale |= material_of(device, &material) ? STALE_PIXEL : 0;
    static float cover;
    caster_t caster;
    if (material)
        caster = caster_of(state, &draw, type, width, data);
    static float crown[4];
    float now = material && material != MATERIAL_WATER ? looks_cover(&caster) : 0.0f, now_crown[4] = {0};
    if (material == MATERIAL_LEAVES)
        looks_crown(&caster, now_crown);
    if (now != cover || memcmp(now_crown, crown, sizeof crown))
        device->stale |= STALE_PIXEL;
    cover = now;
    memcpy(crown, now_crown, sizeof crown);
    if (device->stale & (mood ? STALE_PIXEL | STALE_VERTEX | STALE_PIPELINE : STALE_PIXEL))
        pixel_number = new_pixel_block(device, material, cover, crown);
    draw.vertex_block = vertex_number;
    draw.pixel_block = pixel_number;
    if (device->stale & (STALE_SAMPLERS | STALE_PICTURES))
        use_pictures(state, draw.pictures, device->stale);
    draw.pictures[STAGES] = (SDL_GPUTextureSamplerBinding){tracks ? tracks : white, track_sampler};
    draw.plain = pipeline_for(device, type, width, pass->depth != NULL, VARIANT_PLAIN);
    draw.pipeline = material ? pipeline_for(device, type, width, pass->depth != NULL, material == MATERIAL_WATER ? VARIANT_WATER : material == MATERIAL_GROUND ? VARIANT_GROUND : VARIANT_LOOK) : draw.plain;
    draw.map = material == MATERIAL_GROUND && looks_charts() ? pipeline_for(device, type, width, pass->depth != NULL, VARIANT_MAP) : NULL;
    draw.blob = looks_shadows() && is_blob(state);
    draw.world = looks_on() && pass->picture && (state->format & D3DFVF_POSITION_MASK) == D3DFVF_XYZ && state->projection.m[2][3] != 0.0f && state->states[D3DRS_ZENABLE] &&
                 state->viewport.Width >= pass->width && state->viewport.Height >= pass->height;
    const DWORD *s = state->states;
    draw.sways = material ? caster.kind : 0;
    if (material && material != MATERIAL_WATER && s[D3DRS_ZWRITEENABLE] && !draw.blob && !(state->shader && s[D3DRS_ALPHABLENDENABLE])) {
        caster.picture = draw.pictures[0];
        looks_add(&caster);
    }
    const D3DVIEWPORT9 *v = &state->viewport;
    bool on_screen = (state->format & D3DFVF_POSITION_MASK) == D3DFVF_XYZRHW;
    draw.viewport = on_screen ? (SDL_GPUViewport){0, 0, (float)pass->width, (float)pass->height, 0.0f, 1.0f} : (SDL_GPUViewport){(float)v->X, (float)v->Y, (float)v->Width, (float)v->Height, v->MinZ, v->MaxZ};
    draw.scissor = (SDL_Rect){(int)v->X, (int)v->Y, (int)SDL_min(v->Width, pass->width - v->X), (int)SDL_min(v->Height, pass->height - v->Y)};
    *ADD(draws, draw_t) = draw;
    pass->count++;
    device->stale = 0;
}

void render9_update(picture_t *target, const picture_t *source)
{
    if (target->used == render9_frame)
        flush(false);
    need_texture(target);
    int skipped = 0;
    while (skipped < source->count && source->levels[skipped].width > target->width)
        skipped++;
    for (int i = 0; i < target->count && i + skipped < source->count; i++)
        if (source->levels[i + skipped].data)
            load_level(target->gpu, &target->levels[i], (uint32_t)i, source->levels[i + skipped].data);
}

void render9_copy(picture_t *from, picture_t *to, SDL_GPUFilter filter)
{
    need_texture(from);
    need_texture(to);
    pass_t *pass = ADD(passes, pass_t);
    pass->from = from->resolved ? from->resolved : from->gpu;
    pass->to = to->gpu;
    pass->from_width = from->width;
    pass->from_height = from->height;
    pass->width = to->width;
    pass->height = to->height;
    pass->filter = filter;
    open_pass = false;
}

void render9_without_looks(bool without)
{
    without_looks = without;
}

bool render9_read(picture_t *from, picture_t *to)
{
    need_texture(from);
    level_t *level = &to->levels[0];
    uint32_t size = level->pitch * level->rows;
    if (!level->data)
        level->data = guest_memory((size_t)level->rows * level->pitch);
    SDL_GPUTransferBuffer *buffer = SDL_CreateGPUTransferBuffer(render9_gpu, &(SDL_GPUTransferBufferCreateInfo){.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, .size = size});
    if (!buffer || !level->data)
        return false;
    SDL_GPUCommandBuffer *commands = run_all(true);
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(commands);
    SDL_DownloadFromGPUTexture(copy, &(SDL_GPUTextureRegion){.texture = from->resolved ? from->resolved : from->gpu, .w = level->width, .h = level->height, .d = 1}, &(SDL_GPUTextureTransferInfo){.transfer_buffer = buffer});
    SDL_EndGPUCopyPass(copy);
    SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(commands);
    bool ok = fence && SDL_WaitForGPUFences(render9_gpu, true, &fence, 1);
    void *data = ok ? SDL_MapGPUTransferBuffer(render9_gpu, buffer, false) : NULL;
    if (data) {
        memcpy(level->data, data, size);
        SDL_UnmapGPUTransferBuffer(render9_gpu, buffer);
    }
    SDL_ReleaseGPUTransferBuffer(render9_gpu, buffer);
    take_turn(fence);
    if (!without_looks)
        forget_frame();
    return data != NULL;
}

void render9_forget_picture(picture_t *picture)
{
    looks_forget(picture->gpu);
    if (picture->gpu)
        *ADD(dead_textures, dead_texture_t) = picture->gpu;
    if (picture->resolved)
        *ADD(dead_textures, dead_texture_t) = picture->resolved;
}

void render9_forget_buffer(SDL_GPUBuffer *buffer)
{
    looks_changed(buffer);
    *ADD(dead_buffers, dead_buffer_t) = buffer;
}

bool render9_show(device_t *device)
{
    const picture_t *back = device->back->picture;
    SDL_GPUTexture *screen = NULL;
    next_frame();
    Uint32 width, height;
    SDL_GPUCommandBuffer *commands = run_all(true);
    bool ok = SDL_WaitAndAcquireGPUSwapchainTexture(commands, window, &screen, &width, &height);
    RECT picture;
    display_bars((int)width, (int)height, &picture);
    if (ok && screen && back->gpu)
        SDL_BlitGPUTexture(commands, &(SDL_GPUBlitInfo){.source = {.texture = back->resolved ? back->resolved : back->gpu, .w = back->width, .h = back->height},
                                                        .destination = {.texture = screen, .x = (Uint32)picture.left, .y = (Uint32)picture.top, .w = (Uint32)(picture.right - picture.left), .h = (Uint32)(picture.bottom - picture.top)}, .load_op = SDL_GPU_LOADOP_CLEAR, .clear_color = {0.0f, 0.0f, 0.0f, 1.0f}, .filter = quality_is_old() ? SDL_GPU_FILTER_NEAREST : SDL_GPU_FILTER_LINEAR});
    SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(commands);
    ok &= fence != NULL;
    take_turn(fence);
    static int told;
    if (!ok && told++ < 5)
        log_line("the picture does not reach the window: %s", SDL_GetError());
    forget_frame();
    looks_frame();
    device->stale = STALE_ALL;
    return ok;
}

static void show_nothing(void)
{
    SDL_GPUTexture *screen = NULL;
    SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(render9_gpu);
    if (!commands)
        return;
    if (SDL_WaitAndAcquireGPUSwapchainTexture(commands, window, &screen, NULL, NULL) && screen)
        SDL_EndGPURenderPass(SDL_BeginGPURenderPass(commands, &(SDL_GPUColorTargetInfo){.texture = screen, .clear_color = {0, 0, 0, 1}, .load_op = SDL_GPU_LOADOP_CLEAR,
                                                                                       .store_op = SDL_GPU_STOREOP_STORE}, 1, NULL));
    SDL_SubmitGPUCommandBuffer(commands);
}

bool render9_window(HWND handle, bool wait)
{
    SDL_Window *found = window_of(handle);
    if (!found)
        return false;
    if (found != window && !SDL_ClaimWindowForGPUDevice(render9_gpu, found))
        return false;
    bool is_new = found != window;
    window = found;
    SDL_GPUPresentMode mode = wait ? SDL_GPU_PRESENTMODE_VSYNC : SDL_WindowSupportsGPUPresentMode(render9_gpu, window, SDL_GPU_PRESENTMODE_IMMEDIATE) ? SDL_GPU_PRESENTMODE_IMMEDIATE
                              : SDL_WindowSupportsGPUPresentMode(render9_gpu, window, SDL_GPU_PRESENTMODE_MAILBOX) ? SDL_GPU_PRESENTMODE_MAILBOX : SDL_GPU_PRESENTMODE_VSYNC;
    bool ok = SDL_SetGPUSwapchainParameters(render9_gpu, window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, mode);
    if (ok && is_new)
        show_nothing();
    return ok;
}

int render9_samples(int wanted)
{
    return SDL_GPUTextureSupportsSampleCount(render9_gpu, SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM, sample_count((UINT)wanted)) ? wanted : 0;
}

static SDL_GPUShader *load_shader(SDL_GPUShaderStage stage)
{
    SDL_GPUShaderFormat format = SDL_GetGPUShaderFormats(render9_gpu);
    bool vertex = stage == SDL_GPU_SHADERSTAGE_VERTEX;
    SDL_GPUShaderCreateInfo wanted = {.stage = stage, .num_samplers = vertex ? 0u : SAMPLED, .num_uniform_buffers = 1, .entrypoint = "main"};
    if (format & SDL_GPU_SHADERFORMAT_SPIRV) {
        wanted.format = SDL_GPU_SHADERFORMAT_SPIRV;
        wanted.code = vertex ? scene_vert_spirv : scene_frag_spirv;
        wanted.code_size = vertex ? sizeof scene_vert_spirv : sizeof scene_frag_spirv;
    } else if (format & SDL_GPU_SHADERFORMAT_DXBC) {
        wanted.format = SDL_GPU_SHADERFORMAT_DXBC;
        wanted.code = vertex ? scene_vert_dxbc : scene_frag_dxbc;
        wanted.code_size = vertex ? sizeof scene_vert_dxbc : sizeof scene_frag_dxbc;
    } else {
        wanted.format = SDL_GPU_SHADERFORMAT_MSL;
        wanted.code = vertex ? scene_vert_msl : scene_frag_msl;
        wanted.code_size = vertex ? sizeof scene_vert_msl : sizeof scene_frag_msl;
        wanted.entrypoint = "main0";
    }
    return SDL_CreateGPUShader(render9_gpu, &wanted);
}

bool render9_start(const char *driver)
{
    static const uint32_t bright = 0xFFFFFFFF;
    static const uint8_t zeros[64] = {0};
    render9_gpu = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXBC | SDL_GPU_SHADERFORMAT_MSL, false, driver);
    if (!render9_gpu)
        return false;
    if (!SDL_GPUTextureSupportsFormat(render9_gpu, depth_kind, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET))
        depth_kind = SDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT;
    vertex_shader = load_shader(SDL_GPU_SHADERSTAGE_VERTEX);
    pixel_shader = load_shader(SDL_GPU_SHADERSTAGE_FRAGMENT);
    if (!vertex_shader || !pixel_shader)
        return false;
    looks_start(render9_gpu, &look_vertex, &look_pixel, &map_pixel, &water_pixel, &ground_pixel);
    SDL_SetGPUAllowedFramesInFlight(render9_gpu, FRAMES_AHEAD);
    picture_t *tiny = picture_create(1, 1, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, 1, false, false);
    need_texture(tiny);
    white = tiny->gpu;
    load_level(white, &tiny->levels[0], 0, (const uint8_t *)&bright);
    free(tiny);
    track_sampler = SDL_CreateGPUSampler(render9_gpu, &(SDL_GPUSamplerCreateInfo){.min_filter = SDL_GPU_FILTER_LINEAR, .mag_filter = SDL_GPU_FILTER_LINEAR});
    if (!track_sampler)
        return false;
    nothing = make_buffer(sizeof zeros, SDL_GPU_BUFFERUSAGE_VERTEX);
    load_buffer(nothing, 0, zeros, sizeof zeros);
    return true;
}
