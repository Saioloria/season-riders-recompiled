#ifndef SR_LOOKS_INNER_H
#define SR_LOOKS_INNER_H

#include "render9_inner.h"
#include "settings.h"

typedef enum { SEASON_NONE, SEASON_AUTUMN, SEASON_WINTER, SEASON_SPRING, SEASON_SUMMER } season_kind_t;

typedef struct {
    float glow, colors, sun_x, sun_y, sun_seen, wide;
    SDL_GPUTexture *depth;
    SDL_GPUSampler *plain, *soft;
} finish_t;

SDL_GPUShader *looks_shader(bool vertex, Uint32 samplers, Uint32 blocks, const unsigned char *spirv, size_t spirv_size, const unsigned char *dxbc, size_t dxbc_size, const unsigned char *msl, size_t msl_size);
SDL_GPUTexture *looks_map(SDL_GPUTextureFormat format, UINT width, UINT height, bool depth);
void looks_whole(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *target, SDL_GPUGraphicsPipeline *pipeline, const SDL_GPUTextureSamplerBinding *pictures, Uint32 count);

#define SHADER(name, vertex, samplers, blocks) \
    looks_shader(vertex, samplers, blocks, name##_spirv, sizeof name##_spirv, name##_dxbc, sizeof name##_dxbc, name##_msl, sizeof name##_msl)

typedef struct {
    const D3DMATRIX *to_clip, *view, *roof_space;
    SDL_GPUTexture *roof;
    SDL_GPUSampler *compared;
    float eye[3], box[3], fall[3], color[4], size, sway, seconds, level;
    uint32_t count;
    enum { AIR_SNOW, AIR_POLLEN, AIR_PETAL, AIR_FIREFLY } type;
} air_t;

#define CROWNS 24

typedef enum { PUFF_SOFT, PUFF_DUST, PUFF_WISP, PUFF_LEAF, PUFF_SNOW } puff_kind_t;
typedef enum { HOOF_EARTH, HOOF_SNOW } hoof_dust_t;

typedef struct {
    float places[CROWNS][4], colors[CROWNS][4];
    int count;
} crowns_t;

typedef struct {
    const D3DMATRIX *to_clip, *view, *roof_space;
    SDL_GPUTextureSamplerBinding roof, seen, ground_color, ground_kind, ground_depth;
    float eye[3], sun[3], fog[3], lens[4], map_place[4], seconds, water;
    UINT width, height;
    SDL_GPUTextureFormat format, depth;
    SDL_GPUSampleCount samples;
} season_view_t;

typedef struct {
    const D3DMATRIX *to_clip, *view, *projection;
    SDL_GPUTextureSamplerBinding pictures[4];
    float eye[3], map_place[4], track_place[4], fog[4], fog_color[4], amount, seconds, breeze;
    season_kind_t season;
} grass_t;

SDL_GPUTexture *detail_patterns(SDL_GPUDevice *gpu);
bool grass_start(SDL_GPUDevice *device);
void grass_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const grass_t *grass, SDL_GPUTextureFormat format, SDL_GPUSampleCount samples, SDL_GPUTextureFormat depth);
bool air_start(SDL_GPUDevice *device);
float air_seconds(void);
bool season_start(SDL_GPUDevice *device, SDL_GPUShader *whole);
float season_chance(void);
void leaves_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const season_view_t *now, const crowns_t *crowns, float amount, bool on_ground);
void puffs_hoof(const float *place, const float *way, float seconds, hoof_dust_t type, const float *leaf);
void puffs_breath(const float *mouth, const float *ahead, const float *way, float wide);
void puffs_wisp(const float *place);
void puffs_move(float seconds);
void puffs_forget(void);
void puffs_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const season_view_t *now, float amount);
void mist_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const season_view_t *now, float haze, float low, float high);
void air_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const air_t *air, SDL_GPUTextureFormat format, SDL_GPUSampleCount samples, SDL_GPUTextureFormat depth);
bool finish_start(SDL_GPUDevice *device, SDL_GPUShader *whole);
void finish_prepare(SDL_GPUCommandBuffer *commands, const finish_t *wanted, SDL_GPUTexture *picture, bool readable, SDL_GPUTextureFormat format, UINT width, UINT height);
void finish_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, SDL_GPUTextureFormat format, SDL_GPUSampleCount samples, SDL_GPUTextureFormat depth);

#endif
