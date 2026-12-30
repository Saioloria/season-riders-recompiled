#ifndef SR_EFFECTS_H
#define SR_EFFECTS_H

#include "render9_inner.h"

#define EFFECT_SAMPLERS 15

typedef enum { MATERIAL_NONE, MATERIAL_GROUND, MATERIAL_SOLID, MATERIAL_LEAVES, MATERIAL_WATER, MATERIAL_PLANT } material_t;

typedef struct {
    SDL_GPUBuffer *vertices, *indices;
    SDL_GPUTextureSamplerBinding picture;
    const uint8_t *points;
    const uint16_t *numbers;
    uint32_t vertex_offset, index_offset, first, count, stride;
    int32_t base;
    DWORD format;
    SDL_GPUCullMode cull;
    float limit;
    D3DMATRIX world;
    int kind;
    bool strip, fixed, ground, water;
} thing_t;

typedef struct {
    SDL_GPUShader *vertex, *pixel, *ground, *above, *water;
} effect_shaders_t;

bool effects_start(SDL_GPUDevice *device, effect_shaders_t *shaders);
bool effects_possible(void);
bool effects_on(void);
bool effects_shadows(void);
bool effects_waves(void);
bool effects_watch(void);
bool effects_ground_is_old(void);
bool effects_need_things(void);
void effects_show_kinds(int what);
void effects_frame(void);
bool effects_view(const D3DMATRIX *view, const D3DMATRIX *projection, const D3DVECTOR *light, const float *sky, UINT width, UINT height);
bool effects_seen(const D3DMATRIX *view, const D3DMATRIX *projection);
void effects_add(const thing_t *thing);
void effects_changed(const SDL_GPUBuffer *buffer);
void effects_forget(const SDL_GPUTexture *texture);
void effects_prepare(SDL_GPUCommandBuffer *commands, SDL_GPUBuffer *nothing);
void effects_bind(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, SDL_GPUTexture *white);

#define EFFECT_PARTS 5
#define SHADER(device, name, vertex, samplers, blocks) \
    effects_shader(device, vertex, samplers, blocks, name##_spirv, sizeof name##_spirv, name##_dxbc, sizeof name##_dxbc, name##_msl, sizeof name##_msl)

SDL_GPUShader *effects_shader(SDL_GPUDevice *device, bool vertex, Uint32 samplers, Uint32 blocks, const unsigned char *spirv, size_t spirv_size, const unsigned char *dxbc, size_t dxbc_size, const unsigned char *msl, size_t msl_size);

typedef struct {
    const float *fog, *fog_color;
    SDL_GPUTextureFormat format, depth;
    SDL_GPUSampleCount samples;
} surroundings_t;

bool effects_need_ground(void);
int effects_sway(int kind, float *wind);
void effects_make_ready(int part, const surroundings_t *around);
SDL_GPURenderPass *effects_begin_ground(SDL_GPUCommandBuffer *commands, D3DMATRIX *space);
void effects_end_ground(SDL_GPUCommandBuffer *commands, SDL_GPUBuffer *nothing);
bool effects_after_world(void);
void effects_in_air(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const surroundings_t *around, SDL_GPUTexture *white);
bool effects_finish_picture(void);
void effects_finish(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *picture, bool readable, const surroundings_t *around, UINT width, UINT height);
void effects_finish_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const surroundings_t *around, SDL_GPUTexture *white);
void effects_on_ground(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const surroundings_t *around, SDL_GPUTexture *white);

#endif
