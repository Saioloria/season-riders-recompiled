#ifndef SR_LOOKS_H
#define SR_LOOKS_H

#include "render9_inner.h"

#define LOOK_SAMPLERS 14

typedef enum { MATERIAL_NONE, MATERIAL_GROUND, MATERIAL_SOLID, MATERIAL_LEAVES, MATERIAL_WATER = 5 } material_t;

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
    const float *tint;
    bool strip, fixed, ground;
} caster_t;

bool looks_start(SDL_GPUDevice *device, SDL_GPUShader **vertex, SDL_GPUShader **pixel, SDL_GPUShader **map, SDL_GPUShader **water, SDL_GPUShader **earth);
void looks_frame(void);
bool looks_possible(void);
bool looks_on(void);
bool looks_shadows(void);
bool looks_tracks(void);
float looks_cover(const caster_t *caster);
bool looks_view(const D3DMATRIX *view, const D3DMATRIX *projection, const D3DVECTOR *light, const float *sky, UINT width, UINT height);
void looks_add(const caster_t *caster);
void looks_prepare(SDL_GPUCommandBuffer *commands, SDL_GPUBuffer *nothing);
void looks_bind(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, SDL_GPUTexture *white);
void looks_changed(const SDL_GPUBuffer *buffer);
void looks_finish(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *picture, bool readable, SDL_GPUTextureFormat format, UINT width, UINT height, SDL_GPUTexture *white);
void looks_finish_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, SDL_GPUTextureFormat format, SDL_GPUSampleCount samples, SDL_GPUTextureFormat depth);
bool looks_finishes(void);
void looks_show_kinds(bool show);
bool looks_adds(void);
bool looks_charts(void);
void looks_water(float level);
void looks_hoof(const float *place, const float *way, float seconds);
bool looks_breathes(void);
void looks_breath(const float *mouth, const float *ahead, const float *way, float wide);
bool looks_waves(void);
int looks_sway(int kind, float *wind);
void looks_crown(const caster_t *caster, float *crown);
int looks_sole(void);
SDL_GPURenderPass *looks_begin_ground(SDL_GPUCommandBuffer *commands, D3DMATRIX *space);
void looks_clear_ground(SDL_GPUCommandBuffer *commands, SDL_GPUBuffer *nothing);
void looks_add_ground(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const float *fog, const float *fog_color, SDL_GPUTexture *tracks, SDL_GPUTextureFormat format, SDL_GPUSampleCount samples, SDL_GPUTextureFormat depth);
void looks_add_air(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, SDL_GPUTexture *white, SDL_GPUTextureFormat format, SDL_GPUSampleCount samples, SDL_GPUTextureFormat depth);
void looks_forget(const SDL_GPUTexture *texture);

#endif
