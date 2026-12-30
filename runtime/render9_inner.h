#ifndef SR_RENDER9_INNER_H
#define SR_RENDER9_INNER_H

#include <SDL3/SDL.h>
#include <d3d9.h>
#include <stdbool.h>
#include <stdint.h>

#define STAGES 8
#define SAMPLED (STAGES + 1)
#define LEVELS 14
#define STATES 210
#define STAGE_STATES 33
#define SAMPLER_STATES 14
#define SLOTS 140
#define SHADER_OF_OURS 0x53520000u

typedef struct note {
    struct note *next;
    GUID id;
    DWORD size;
    bool object;
    BYTE data[];
} note_t;

typedef struct {
    uint8_t *data;
    UINT width, height, pitch, rows;
    bool dirty, writing;
} level_t;

typedef struct {
    SDL_GPUTexture *gpu, *resolved;
    D3DFORMAT format;
    SDL_GPUTextureFormat kind;
    UINT width, height, samples;
    DWORD usage;
    D3DPOOL pool;
    int count, made_of;
    float tint[4];
    unsigned used;
    uint32_t sum;
    bool target, depth, stale;
    level_t levels[LEVELS];
} picture_t;

typedef struct device device_t;
typedef struct texture texture_t;

typedef struct {
    IDirect3DSurface9Vtbl *table;
    LONG references;
    device_t *device;
    texture_t *owner;
    UINT level;
    picture_t *picture;
    note_t *notes;
} surface_t;

struct texture {
    IDirect3DTexture9Vtbl *table;
    LONG references;
    device_t *device;
    picture_t *picture;
    surface_t *surfaces[LEVELS];
    note_t *notes;
};

typedef struct {
    IDirect3DVertexBuffer9Vtbl *table;
    LONG references;
    device_t *device;
    note_t *notes;
    bool index;
    UINT size, first, end;
    DWORD usage, format;
    D3DPOOL pool;
    uint8_t *data;
    SDL_GPUBuffer *gpu, *streamed;
    unsigned used, changes, streamed_changes, streamed_frame;
    uint32_t streamed_first, streamed_size, streamed_at;
} buffer_t;

typedef struct {
    IDirect3DPixelShader9Vtbl *table;
    LONG references;
    device_t *device;
    int kind;
} shader_t;

typedef struct {
    DWORD states[STATES], stages[STAGES][STAGE_STATES], samplers[STAGES][SAMPLER_STATES], format;
    texture_t *textures[STAGES];
    buffer_t *vertices, *indices;
    UINT offset, stride;
    shader_t *shader;
    D3DMATRIX world, view, projection, matrices[STAGES];
    D3DMATERIAL9 material;
    D3DLIGHT9 light;
    D3DVIEWPORT9 viewport;
    float plane[4];
    bool lit;
} state_t;

typedef struct {
    IDirect3DStateBlock9Vtbl *table;
    LONG references;
    device_t *device;
    bool recorded;
    state_t before, state;
} block_t;

typedef enum { STALE_VERTEX = 1, STALE_PIXEL = 2, STALE_PIPELINE = 4, STALE_SAMPLERS = 8, STALE_PICTURES = 16, STALE_ALL = 31 } stale_t;

struct device {
    IDirect3DDevice9ExVtbl *table;
    LONG references;
    IDirect3D9Ex *parent;
    HWND window;
    D3DPRESENT_PARAMETERS parameters;
    D3DDEVICE_CREATION_PARAMETERS creation;
    surface_t *back, *depth, *target, *usual_depth;
    state_t state;
    block_t *recording;
    unsigned stale;
};

extern CRITICAL_SECTION render9_lock;
extern unsigned render9_frame, render9_touched;
extern SDL_GPUDevice *render9_gpu;

#define LOCKED(what) \
    do { \
        EnterCriticalSection(&render9_lock); \
        what; \
        LeaveCriticalSection(&render9_lock); \
    } while (0)

__declspec(noreturn) void render9_stop(const char *format, ...);
int render9_code_start(void);
int render9_code_end(void);
void render9_fill(void *table, int count);

SDL_GPUTextureFormat picture_kind(D3DFORMAT format);
UINT picture_pitch(D3DFORMAT format, UINT width);
UINT picture_rows(D3DFORMAT format, UINT height);
picture_t *picture_create(UINT width, UINT height, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, UINT samples, bool target, bool depth);
void picture_destroy(picture_t *picture);
HRESULT picture_lock(picture_t *picture, UINT level, D3DLOCKED_RECT *locked, const RECT *area, DWORD flags);
HRESULT picture_unlock(picture_t *picture, UINT level);

surface_t *surface_create(device_t *device, texture_t *owner, UINT level, picture_t *picture);
texture_t *texture_create(device_t *device, picture_t *picture);
buffer_t *buffer_create(device_t *device, bool index, UINT size, DWORD usage, DWORD format, D3DPOOL pool);
shader_t *shader_create(device_t *device, const DWORD *code);
block_t *block_create(device_t *device);
void state_hold(state_t *state, bool hold);

bool render9_start(const char *driver);
bool render9_window(HWND window, bool wait);
int render9_samples(int wanted);
void render9_clear(device_t *device, DWORD flags, D3DCOLOR color, float depth, DWORD stencil);
void render9_draw(device_t *device, D3DPRIMITIVETYPE type, UINT first, UINT primitives, bool indexed, INT base, UINT lowest, UINT vertices, const void *data, UINT stride);
void render9_update(picture_t *target, const picture_t *source);
void render9_copy(picture_t *from, picture_t *to, SDL_GPUFilter filter);
bool render9_read(picture_t *from, picture_t *to);
void render9_forget_picture(picture_t *picture);
void render9_forget_buffer(SDL_GPUBuffer *buffer);
bool render9_show(device_t *device);
void render9_flush(void);
void draw_list_add(const device_t *device, D3DPRIMITIVETYPE type, UINT count, bool indexed, bool streamed);
uint32_t draw_list_sum(picture_t *picture);

#endif
