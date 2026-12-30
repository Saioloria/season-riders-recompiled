#ifndef SR_EFFECTS_INNER_H
#define SR_EFFECTS_INNER_H

#include "effects.h"
#include "settings.h"

#define GROUND_DEEP 120.0f

#define SUN_PARTS 3

typedef struct {
    D3DMATRIX view, projection, to_clip;
    float eye[3], to_sun[3], sun_shown[3], sky[3], mist[4], seconds, wind, clear;
    UINT width, height;
    unsigned frame;
    bool seen, prepared;
} scene_view_t;

typedef struct {
    D3DMATRIX space[SUN_PARTS];
    float reach[SUN_PARTS];
    int parts, size;
} sun_t;

typedef struct {
    D3DMATRIX space;
    float middle[2], reach, height, ahead[2];
    unsigned frame;
    uint64_t drawn;
    SDL_GPUTexture *color, *surface, *depth;
} ground_map_t;

extern scene_view_t effects_scene;
extern ground_map_t effects_ground;

SDL_GPUShader *effects_shader(SDL_GPUDevice *device, bool vertex, Uint32 samplers, Uint32 blocks, const unsigned char *spirv, size_t spirv_size, const unsigned char *dxbc, size_t dxbc_size, const unsigned char *msl, size_t msl_size);
SDL_GPUTexture *effects_map(SDL_GPUDevice *device, SDL_GPUTextureFormat format, UINT width, UINT height, bool depth);
D3DMATRIX effects_times(const D3DMATRIX *a, const D3DMATRIX *b);
float effects_dot(const float *a, const float *b);

#define SHADER(device, name, vertex, samplers, blocks) \
    effects_shader(device, vertex, samplers, blocks, name##_spirv, sizeof name##_spirv, name##_dxbc, sizeof name##_dxbc, name##_msl, sizeof name##_msl)

bool things_start(SDL_GPUDevice *device);
void things_frame(bool on);
void things_drawn(void);
void things_seen(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *depth, UINT width, UINT height, SDL_GPUBuffer *nothing);
void things_from_sun(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *depth, const sun_t *sun, SDL_GPUBuffer *nothing);

void things_on_ground(SDL_GPUCommandBuffer *commands, const ground_map_t *map, SDL_GPUBuffer *nothing);

bool ground_start(SDL_GPUDevice *device);
bool ground_needs_drawing(float reach);
SDL_GPURenderPass *ground_begin(SDL_GPUCommandBuffer *commands, float reach, D3DMATRIX *space);
float ground_seconds(void);

bool tracks_start(SDL_GPUDevice *device);
SDL_GPUTexture *tracks_map(SDL_GPUCommandBuffer *commands, float *place);

bool grass_start(SDL_GPUDevice *device);
float grass_reach(grass_t strength);
void grass_make_ready(const surroundings_t *around);
void grass_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, grass_t strength, const surroundings_t *around, const sun_t *sun, SDL_GPUTexture *sun_map, SDL_GPUSampler *compared, SDL_GPUTexture *tracks, const float *track_place);

typedef struct {
    D3DMATRIX space;
    float middle[2], reach, height;
    uint64_t drawn;
    SDL_GPUTexture *depth;
} roof_map_t;

#define CROWN_POINTS 48

typedef struct {
    const SDL_GPUBuffer *from;
    SDL_GPUTextureSamplerBinding picture;
    uint32_t hash;
    int count;
    float middle[3], radius, points[CROWN_POINTS][5];
} crown_t;

typedef enum { SEASON_AUTUMN, SEASON_WINTER, SEASON_SPRING, SEASON_SUMMER } season_t;

season_t effects_season(void);

int things_crowns(const crown_t **crowns);
bool things_water(float *height);
void things_from_above(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *depth, const D3DMATRIX *space, float reach, UINT size, SDL_GPUBuffer *nothing);

bool air_start(SDL_GPUDevice *device);
void air_prepare(SDL_GPUCommandBuffer *commands, SDL_GPUBuffer *nothing);
void rain_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, rain_t strength, const surroundings_t *around);
const roof_map_t *air_roof(void);
void air_make_ready(const surroundings_t *around);
void air_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, strength_t strength, const surroundings_t *around);

bool puffs_start(SDL_GPUDevice *device);
void puffs_make_ready(const surroundings_t *around);
void puffs_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, strength_t strength, const surroundings_t *around);

typedef struct {
    int bloom, rays, vignette, focus, filter, strength, rain;
    SDL_GPUTexture *depth;
} finish_t;

bool finish_start(SDL_GPUDevice *device);
void finish_make_ready(const surroundings_t *around);
void finish_prepare(SDL_GPUCommandBuffer *commands, const finish_t *wanted, SDL_GPUTexture *picture, bool readable, SDL_GPUTextureFormat format, UINT width, UINT height);
void finish_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const surroundings_t *around, SDL_GPUTexture *white);
SDL_GPUTexture *corners_depth(SDL_GPUCommandBuffer *commands, SDL_GPUBuffer *nothing);

SDL_GPUGraphicsPipeline *effects_floating(SDL_GPUDevice *device, SDL_GPUShader *vertex, SDL_GPUShader *pixel, const surroundings_t *around);

#define LAMPS 8
#define HALOS 24

typedef struct {
    float place[3], strength, size, away;
} lamp_t;

int things_lamps(lamp_t *lamps, float furthest);
float lamp_fade(const lamp_t *lamps, int count, int number, int most, float furthest);

bool halo_start(SDL_GPUDevice *device);
void halo_make_ready(const surroundings_t *around);
void halo_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const lamp_t *lamps, int count, float strength, const surroundings_t *around);

bool snowfield_start(SDL_GPUDevice *device);
float snowfield_reach(strength_t strength);
void snowfield_make_ready(const surroundings_t *around);
void snowfield_draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, strength_t strength, const surroundings_t *around, const sun_t *sun, SDL_GPUTexture *sun_map, SDL_GPUSampler *compared, SDL_GPUTexture *tracks, const float *track_place);

void sun_aim(sun_t *sun, strength_t strength);
void sun_find(const D3DVECTOR *light);

bool corners_start(SDL_GPUDevice *device);
SDL_GPUTexture *corners_draw(SDL_GPUCommandBuffer *commands, strength_t strength, SDL_GPUBuffer *nothing, SDL_GPUTexture **depth);

#endif
