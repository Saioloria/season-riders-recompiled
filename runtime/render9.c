#define COBJMACROS
#include "render9.h"

#include <float.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "api.h"
#include "curve.h"
#include "graphics.h"
#include "log.h"
#include "options.h"
#include "render9_inner.h"
#include "render9_ways.h"

#define SELF device_t *self = (device_t *)raw
#define STOPPED 0xE0535239u
#define MODES 256
#define TRUSTED_MAKER 0x10DE

#pragma code_seg(".r9$a")
int render9_code_start(void)
{
    return 1;
}
#pragma code_seg(".r9$z")
int render9_code_end(void)
{
    return 2;
}
#pragma code_seg()

static bool active;

__declspec(noreturn) void render9_stop(const char *format, ...)
{
    char text[400];
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(text, sizeof text, format, arguments);
    va_end(arguments);
    log_line("our renderer stops: %s", text);
    api_give_up();
#ifdef _WIN32
    for (;;)
        RaiseException(STOPPED, EXCEPTION_NONCONTINUABLE, 0, NULL);
#else
    abort();
#endif
}

static void warn(const char *what, DWORD number, DWORD value)
{
    static struct {
        DWORD number, value;
    } told[32];
    static int count;
    for (int i = 0; i < count; i++)
        if (told[i].number == number && told[i].value == value)
            return;
    if (count == (int)SDL_arraysize(told))
        return;
    told[count].number = number;
    told[count++].value = value;
    log_line("our renderer does not know %s %lu with %08lX", what, number, value);
}

#define TEN(X, n) X(n##0) X(n##1) X(n##2) X(n##3) X(n##4) X(n##5) X(n##6) X(n##7) X(n##8) X(n##9)
#define ALL_SLOTS(X) TEN(X, ) TEN(X, 1) TEN(X, 2) TEN(X, 3) TEN(X, 4) TEN(X, 5) TEN(X, 6) TEN(X, 7) TEN(X, 8) TEN(X, 9) TEN(X, 10) TEN(X, 11) TEN(X, 12) TEN(X, 13)
#define STOP_AT(n) \
    static void missing_##n(void) \
    { \
        render9_stop("function %d of an object is not there", n); \
    }
ALL_SLOTS(STOP_AT)
#define NAME_OF(n) missing_##n,
static void (*const missing[SLOTS])(void) = {ALL_SLOTS(NAME_OF)};

void render9_fill(void *table, int count)
{
    for (int i = 0; i < count; i++)
        ((void (**)(void))table)[i] = missing[i];
}

bool render9_active(void)
{
    return active;
}

int render9_prepare(IDirect3DDevice9 *device, int *all)
{
    if (device)
        ways_prepare(((device_t *)device)->back->picture);
    return ways_ready(all);
}

void render9_finish(void)
{
    if (active)
        LOCKED(render9_flush());
}

bool render9_is_quick(uint32_t address)
{
    return address - (uint32_t)(ULONG_PTR)render9_code_start < (uint32_t)(ULONG_PTR)render9_code_end - (uint32_t)(ULONG_PTR)render9_code_start;
}

static const struct {
    int state;
    DWORD value;
} usual_states[] = {
    {D3DRS_ZENABLE, 1}, {D3DRS_FILLMODE, D3DFILL_SOLID}, {D3DRS_SHADEMODE, D3DSHADE_GOURAUD}, {D3DRS_ZWRITEENABLE, 1}, {D3DRS_LASTPIXEL, 1}, {D3DRS_SRCBLEND, D3DBLEND_ONE},
    {D3DRS_DESTBLEND, D3DBLEND_ZERO}, {D3DRS_CULLMODE, D3DCULL_CCW}, {D3DRS_ZFUNC, D3DCMP_LESSEQUAL}, {D3DRS_ALPHAFUNC, D3DCMP_ALWAYS}, {D3DRS_FOGEND, 0x3F800000}, {D3DRS_FOGDENSITY, 0x3F800000},
    {D3DRS_STENCILFAIL, 1}, {D3DRS_STENCILZFAIL, 1}, {D3DRS_STENCILPASS, 1}, {D3DRS_STENCILFUNC, D3DCMP_ALWAYS}, {D3DRS_STENCILMASK, 0xFFFFFFFF}, {D3DRS_STENCILWRITEMASK, 0xFFFFFFFF},
    {D3DRS_TEXTUREFACTOR, 0xFFFFFFFF}, {D3DRS_CLIPPING, 1}, {D3DRS_LIGHTING, 1}, {D3DRS_COLORVERTEX, 1}, {D3DRS_LOCALVIEWER, 1}, {D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_COLOR1},
    {D3DRS_SPECULARMATERIALSOURCE, D3DMCS_COLOR2}, {D3DRS_POINTSIZE, 0x3F800000}, {D3DRS_POINTSIZE_MIN, 0x3F800000}, {D3DRS_POINTSCALE_A, 0x3F800000}, {D3DRS_MULTISAMPLEANTIALIAS, 1},
    {D3DRS_MULTISAMPLEMASK, 0xFFFFFFFF}, {D3DRS_PATCHEDGESTYLE, 0}, {D3DRS_POINTSIZE_MAX, 0x42800000}, {D3DRS_COLORWRITEENABLE, 15}, {D3DRS_TWEENFACTOR, 0}, {D3DRS_BLENDOP, D3DBLENDOP_ADD},
    {D3DRS_POSITIONDEGREE, D3DDEGREE_CUBIC}, {D3DRS_NORMALDEGREE, D3DDEGREE_LINEAR}, {D3DRS_MINTESSELLATIONLEVEL, 0x3F800000}, {D3DRS_MAXTESSELLATIONLEVEL, 0x3F800000}, {D3DRS_ADAPTIVETESS_Z, 0x3F800000},
    {D3DRS_CCW_STENCILFAIL, 1}, {D3DRS_CCW_STENCILZFAIL, 1}, {D3DRS_CCW_STENCILPASS, 1}, {D3DRS_CCW_STENCILFUNC, D3DCMP_ALWAYS}, {D3DRS_COLORWRITEENABLE1, 15}, {D3DRS_COLORWRITEENABLE2, 15},
    {D3DRS_COLORWRITEENABLE3, 15}, {D3DRS_BLENDFACTOR, 0xFFFFFFFF}, {D3DRS_SRCBLENDALPHA, D3DBLEND_ONE}, {D3DRS_DESTBLENDALPHA, D3DBLEND_ZERO}, {D3DRS_BLENDOPALPHA, D3DBLENDOP_ADD}};

static D3DMATRIX same(void)
{
    D3DMATRIX matrix = {0};
    for (int i = 0; i < 4; i++)
        matrix.m[i][i] = 1.0f;
    return matrix;
}

static void usual_state(state_t *state)
{
    memset(state, 0, sizeof *state);
    for (size_t i = 0; i < SDL_arraysize(usual_states); i++)
        state->states[usual_states[i].state] = usual_states[i].value;
    for (int i = 0; i < STAGES; i++) {
        DWORD *stage = state->stages[i], *sampler = state->samplers[i];
        stage[D3DTSS_COLOROP] = i ? D3DTOP_DISABLE : D3DTOP_MODULATE;
        stage[D3DTSS_ALPHAOP] = i ? D3DTOP_DISABLE : D3DTOP_SELECTARG1;
        stage[D3DTSS_COLORARG1] = stage[D3DTSS_ALPHAARG1] = D3DTA_TEXTURE;
        stage[D3DTSS_COLORARG2] = stage[D3DTSS_ALPHAARG2] = stage[D3DTSS_COLORARG0] = stage[D3DTSS_ALPHAARG0] = stage[D3DTSS_RESULTARG] = D3DTA_CURRENT;
        stage[D3DTSS_TEXCOORDINDEX] = (DWORD)i;
        sampler[D3DSAMP_ADDRESSU] = sampler[D3DSAMP_ADDRESSV] = sampler[D3DSAMP_ADDRESSW] = D3DTADDRESS_WRAP;
        sampler[D3DSAMP_MAGFILTER] = sampler[D3DSAMP_MINFILTER] = D3DTEXF_POINT;
        sampler[D3DSAMP_MAXANISOTROPY] = 1;
        state->matrices[i] = same();
    }
    state->world = state->view = state->projection = same();
    state->material.Diffuse = (D3DCOLORVALUE){1.0f, 1.0f, 1.0f, 1.0f};
    state->light = (D3DLIGHT9){.Type = D3DLIGHT_DIRECTIONAL, .Diffuse = {1.0f, 1.0f, 1.0f, 0.0f}, .Direction = {0.0f, 0.0f, 1.0f}};
}

#pragma code_seg(".r9$m")

static ULONG STDMETHODCALLTYPE device_add(IDirect3DDevice9Ex *raw)
{
    return (ULONG)InterlockedIncrement(&((device_t *)raw)->references);
}

static ULONG STDMETHODCALLTYPE device_release(IDirect3DDevice9Ex *raw)
{
    return (ULONG)InterlockedDecrement(&((device_t *)raw)->references);
}

static HRESULT STDMETHODCALLTYPE device_query(IDirect3DDevice9Ex *raw, REFIID id, void **object)
{
    (void)id;
    *object = raw;
    device_add(raw);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE device_level(IDirect3DDevice9Ex *raw)
{
    (void)raw;
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE device_parent(IDirect3DDevice9Ex *raw, IDirect3D9 **parent)
{
    SELF;
    *parent = (IDirect3D9 *)self->parent;
    IDirect3D9_AddRef(*parent);
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE device_abilities(IDirect3DDevice9Ex *raw, D3DCAPS9 *abilities)
{
    return IDirect3D9Ex_GetDeviceCaps(((device_t *)raw)->parent, D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, abilities);
}

static HRESULT STDMETHODCALLTYPE device_mode(IDirect3DDevice9Ex *raw, UINT chain, D3DDISPLAYMODE *mode)
{
    (void)chain;
    return IDirect3D9Ex_GetAdapterDisplayMode(((device_t *)raw)->parent, D3DADAPTER_DEFAULT, mode);
}

static HRESULT STDMETHODCALLTYPE device_creation(IDirect3DDevice9Ex *raw, D3DDEVICE_CREATION_PARAMETERS *parameters)
{
    *parameters = ((device_t *)raw)->creation;
    return D3D_OK;
}

static UINT STDMETHODCALLTYPE device_chains(IDirect3DDevice9Ex *raw)
{
    (void)raw;
    return 1;
}

static UINT STDMETHODCALLTYPE device_memory(IDirect3DDevice9Ex *raw)
{
    (void)raw;
    return 1024u << 20;
}

static HRESULT give(void *created, void **place)
{
    *place = created;
    return created ? D3D_OK : E_OUTOFMEMORY;
}

static HRESULT STDMETHODCALLTYPE device_texture(IDirect3DDevice9Ex *raw, UINT width, UINT height, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DTexture9 **texture, HANDLE *shared)
{
    (void)shared;
    if (picture_kind(format) == SDL_GPU_TEXTUREFORMAT_INVALID || usage & D3DUSAGE_AUTOGENMIPMAP || !width || !height) {
        warn("a texture of format", format, usage);
        return D3DERR_INVALIDCALL;
    }
    picture_t *picture = picture_create(width, height, levels, usage, format, pool, 1, (usage & D3DUSAGE_RENDERTARGET) != 0, false);
    return picture ? give(texture_create((device_t *)raw, picture), (void **)texture) : E_OUTOFMEMORY;
}

static HRESULT STDMETHODCALLTYPE device_vertices(IDirect3DDevice9Ex *raw, UINT size, DWORD usage, DWORD format, D3DPOOL pool, IDirect3DVertexBuffer9 **buffer, HANDLE *shared)
{
    (void)shared;
    return give(buffer_create((device_t *)raw, false, size, usage, format, pool), (void **)buffer);
}

static HRESULT STDMETHODCALLTYPE device_indices(IDirect3DDevice9Ex *raw, UINT size, DWORD usage, D3DFORMAT format, D3DPOOL pool, IDirect3DIndexBuffer9 **buffer, HANDLE *shared)
{
    (void)shared;
    if (format != D3DFMT_INDEX16)
        render9_stop("indices of format %d", (int)format);
    return give(buffer_create((device_t *)raw, true, size, usage, format, pool), (void **)buffer);
}

static HRESULT make_surface(device_t *device, UINT width, UINT height, D3DFORMAT format, D3DPOOL pool, D3DMULTISAMPLE_TYPE samples, bool target, bool depth, IDirect3DSurface9 **surface)
{
    if (picture_kind(format) == SDL_GPU_TEXTUREFORMAT_INVALID)
        return D3DERR_INVALIDCALL;
    picture_t *picture = picture_create(width, height, 1, target ? D3DUSAGE_RENDERTARGET : depth ? D3DUSAGE_DEPTHSTENCIL : 0, format, pool, (UINT)samples, target, depth);
    return picture ? give(surface_create(device, NULL, 0, picture), (void **)surface) : E_OUTOFMEMORY;
}

static HRESULT STDMETHODCALLTYPE device_target(IDirect3DDevice9Ex *raw, UINT width, UINT height, D3DFORMAT format, D3DMULTISAMPLE_TYPE samples, DWORD quality, BOOL lockable, IDirect3DSurface9 **surface, HANDLE *shared)
{
    (void)quality;
    (void)lockable;
    (void)shared;
    return make_surface((device_t *)raw, width, height, format, D3DPOOL_DEFAULT, samples, true, false, surface);
}

static HRESULT STDMETHODCALLTYPE device_depth(IDirect3DDevice9Ex *raw, UINT width, UINT height, D3DFORMAT format, D3DMULTISAMPLE_TYPE samples, DWORD quality, BOOL discard, IDirect3DSurface9 **surface, HANDLE *shared)
{
    (void)quality;
    (void)discard;
    (void)shared;
    return make_surface((device_t *)raw, width, height, format, D3DPOOL_DEFAULT, samples, false, true, surface);
}

static HRESULT STDMETHODCALLTYPE device_plain(IDirect3DDevice9Ex *raw, UINT width, UINT height, D3DFORMAT format, D3DPOOL pool, IDirect3DSurface9 **surface, HANDLE *shared)
{
    (void)shared;
    return make_surface((device_t *)raw, width, height, format, pool, D3DMULTISAMPLE_NONE, false, false, surface);
}

static HRESULT STDMETHODCALLTYPE device_update(IDirect3DDevice9Ex *raw, IDirect3DBaseTexture9 *from, IDirect3DBaseTexture9 *to)
{
    (void)raw;
    LOCKED(render9_update(((texture_t *)to)->picture, ((texture_t *)from)->picture));
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE device_read(IDirect3DDevice9Ex *raw, IDirect3DSurface9 *from, IDirect3DSurface9 *to)
{
    bool ok;
    LOCKED(ok = render9_read(((surface_t *)from)->picture, ((surface_t *)to)->picture); ((device_t *)raw)->stale = STALE_ALL);
    return ok ? D3D_OK : D3DERR_DRIVERINTERNALERROR;
}

static HRESULT STDMETHODCALLTYPE device_stretch(IDirect3DDevice9Ex *raw, IDirect3DSurface9 *from, const RECT *source, IDirect3DSurface9 *to, const RECT *target, D3DTEXTUREFILTERTYPE filter)
{
    (void)raw;
    if (source || target)
        render9_stop("only a part of a surface is stretched");
    LOCKED(render9_copy(((surface_t *)from)->picture, ((surface_t *)to)->picture, filter == D3DTEXF_LINEAR ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST));
    return D3D_OK;
}

static void hold(surface_t **place, surface_t *surface)
{
    surface_t *old = *place;
    if (surface)
        IDirect3DSurface9_AddRef((IDirect3DSurface9 *)surface);
    *place = surface;
    if (old)
        IDirect3DSurface9_Release((IDirect3DSurface9 *)old);
}

static HRESULT take(surface_t *surface, IDirect3DSurface9 **place)
{
    *place = (IDirect3DSurface9 *)surface;
    if (!surface)
        return D3DERR_NOTFOUND;
    IDirect3DSurface9_AddRef(*place);
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE device_back(IDirect3DDevice9Ex *raw, UINT chain, UINT number, D3DBACKBUFFER_TYPE type, IDirect3DSurface9 **surface)
{
    (void)chain;
    (void)number;
    (void)type;
    return take(((device_t *)raw)->back, surface);
}

static HRESULT STDMETHODCALLTYPE device_set_target(IDirect3DDevice9Ex *raw, DWORD number, IDirect3DSurface9 *surface)
{
    SELF;
    if (number || !surface)
        return number && !surface ? D3D_OK : D3DERR_INVALIDCALL;
    EnterCriticalSection(&render9_lock);
    hold(&self->target, (surface_t *)surface);
    const level_t *level = &self->target->picture->levels[self->target->level];
    self->state.viewport = (D3DVIEWPORT9){0, 0, level->width, level->height, 0.0f, 1.0f};
    self->stale |= STALE_VERTEX | STALE_PIPELINE;
    LeaveCriticalSection(&render9_lock);
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE device_get_target(IDirect3DDevice9Ex *raw, DWORD number, IDirect3DSurface9 **surface)
{
    return number ? D3DERR_INVALIDCALL : take(((device_t *)raw)->target, surface);
}

static HRESULT STDMETHODCALLTYPE device_set_depth(IDirect3DDevice9Ex *raw, IDirect3DSurface9 *surface)
{
    SELF;
    LOCKED(hold(&self->depth, (surface_t *)surface); self->stale |= STALE_PIPELINE);
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE device_get_depth(IDirect3DDevice9Ex *raw, IDirect3DSurface9 **surface)
{
    return take(((device_t *)raw)->depth, surface);
}

static HRESULT STDMETHODCALLTYPE device_clear(IDirect3DDevice9Ex *raw, DWORD count, const D3DRECT *parts, DWORD flags, D3DCOLOR color, float depth, DWORD stencil)
{
    if (count && parts)
        render9_stop("only parts of the picture are cleared");
    LOCKED(render9_clear((device_t *)raw, flags, color, depth, stencil));
    return D3D_OK;
}

static D3DMATRIX *matrix_of(state_t *state, D3DTRANSFORMSTATETYPE which)
{
    if (which == D3DTS_WORLD)
        return &state->world;
    if (which == D3DTS_VIEW)
        return &state->view;
    if (which == D3DTS_PROJECTION)
        return &state->projection;
    if (which >= D3DTS_TEXTURE0 && which < D3DTS_TEXTURE0 + STAGES)
        return &state->matrices[which - D3DTS_TEXTURE0];
    render9_stop("the matrix %d is set", (int)which);
}

static HRESULT STDMETHODCALLTYPE device_set_transform(IDirect3DDevice9Ex *raw, D3DTRANSFORMSTATETYPE which, const D3DMATRIX *matrix)
{
    SELF;
    LOCKED(*matrix_of(&self->state, which) = *matrix; self->stale |= STALE_VERTEX);
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE device_get_transform(IDirect3DDevice9Ex *raw, D3DTRANSFORMSTATETYPE which, D3DMATRIX *matrix)
{
    *matrix = *matrix_of(&((device_t *)raw)->state, which);
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE device_set_view(IDirect3DDevice9Ex *raw, const D3DVIEWPORT9 *viewport)
{
    SELF;
    LOCKED(self->state.viewport = *viewport; self->stale |= STALE_VERTEX);
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE device_get_view(IDirect3DDevice9Ex *raw, D3DVIEWPORT9 *viewport)
{
    *viewport = ((device_t *)raw)->state.viewport;
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE device_material(IDirect3DDevice9Ex *raw, const D3DMATERIAL9 *material)
{
    SELF;
    LOCKED(self->state.material = *material; self->stale |= STALE_VERTEX);
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE device_light(IDirect3DDevice9Ex *raw, DWORD number, const D3DLIGHT9 *light)
{
    SELF;
    if (number)
        render9_stop("the light %lu is set", number);
    LOCKED(self->state.light = *light; self->stale |= STALE_VERTEX);
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE device_light_on(IDirect3DDevice9Ex *raw, DWORD number, BOOL on)
{
    SELF;
    if (number && on)
        render9_stop("the light %lu is on", number);
    if (!number)
        LOCKED(self->state.lit = on; self->stale |= STALE_VERTEX);
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE device_plane(IDirect3DDevice9Ex *raw, DWORD number, const float *plane)
{
    SELF;
    if (number)
        render9_stop("the clip plane %lu is set", number);
    LOCKED(memcpy(self->state.plane, plane, sizeof self->state.plane); self->stale |= STALE_VERTEX);
    return D3D_OK;
}

static unsigned touches(D3DRENDERSTATETYPE state)
{
    switch (state) {
    case D3DRS_ZENABLE: case D3DRS_FILLMODE: case D3DRS_ZWRITEENABLE: case D3DRS_ZFUNC: case D3DRS_SRCBLEND: case D3DRS_DESTBLEND: case D3DRS_CULLMODE: case D3DRS_ALPHABLENDENABLE:
    case D3DRS_STENCILENABLE: case D3DRS_BLENDOP: case D3DRS_SEPARATEALPHABLENDENABLE:
        return STALE_PIPELINE;
    case D3DRS_ALPHATESTENABLE: case D3DRS_ALPHAREF: case D3DRS_ALPHAFUNC: case D3DRS_FOGCOLOR: case D3DRS_TEXTUREFACTOR:
        return STALE_PIXEL;
    case D3DRS_FOGENABLE: case D3DRS_FOGTABLEMODE: case D3DRS_FOGSTART: case D3DRS_FOGEND: case D3DRS_RANGEFOGENABLE: case D3DRS_FOGVERTEXMODE: case D3DRS_LIGHTING: case D3DRS_AMBIENT: case D3DRS_CLIPPLANEENABLE:
        return STALE_VERTEX;
    case D3DRS_MULTISAMPLEANTIALIAS: case D3DRS_SHADEMODE: case D3DRS_FOGDENSITY: case D3DRS_LASTPIXEL: case D3DRS_DITHERENABLE: case D3DRS_CLIPPING:
        return 0;
    default:
        return ~0u;
    }
}

static HRESULT STDMETHODCALLTYPE device_set_state(IDirect3DDevice9Ex *raw, D3DRENDERSTATETYPE state, DWORD value)
{
    SELF;
    if ((unsigned)state >= STATES || self->state.states[state] == value)
        return D3D_OK;
    unsigned touched = touches(state);
    if (touched == ~0u)
        warn("the state", state, value);
    else
        LOCKED(self->state.states[state] = value; self->stale |= touched);
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE device_get_state(IDirect3DDevice9Ex *raw, D3DRENDERSTATETYPE state, DWORD *value)
{
    *value = (unsigned)state < STATES ? ((device_t *)raw)->state.states[state] : 0;
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE device_block(IDirect3DDevice9Ex *raw, D3DSTATEBLOCKTYPE type, IDirect3DStateBlock9 **block)
{
    HRESULT result;
    if (type != D3DSBT_ALL)
        render9_stop("states of kind %d are kept", (int)type);
    LOCKED(result = give(block_create((device_t *)raw), (void **)block));
    return result;
}

static HRESULT STDMETHODCALLTYPE device_begin_block(IDirect3DDevice9Ex *raw)
{
    SELF;
    if (self->recording)
        return D3DERR_INVALIDCALL;
    LOCKED(self->recording = block_create(self));
    return self->recording ? D3D_OK : E_OUTOFMEMORY;
}

static HRESULT STDMETHODCALLTYPE device_end_block(IDirect3DDevice9Ex *raw, IDirect3DStateBlock9 **block)
{
    SELF;
    block_t *made = self->recording;
    if (!made)
        return D3DERR_INVALIDCALL;
    EnterCriticalSection(&render9_lock);
    made->recorded = true;
    made->before = made->state;
    made->state = self->state;
    self->state = made->before;
    state_hold(&self->state, true);
    self->recording = NULL;
    self->stale = STALE_ALL;
    LeaveCriticalSection(&render9_lock);
    *block = (IDirect3DStateBlock9 *)made;
    return D3D_OK;
}

void render9_made_of(IDirect3DBaseTexture9 *texture, int kind)
{
    if (render9_active())
        ((texture_t *)texture)->picture->made_of = kind;
}

static HRESULT STDMETHODCALLTYPE device_set_texture(IDirect3DDevice9Ex *raw, DWORD stage, IDirect3DBaseTexture9 *texture)
{
    SELF;
    texture_t *old;
    if (stage >= STAGES)
        return D3DERR_INVALIDCALL;
    EnterCriticalSection(&render9_lock);
    old = self->state.textures[stage];
    if (old == (texture_t *)texture) {
        LeaveCriticalSection(&render9_lock);
        return D3D_OK;
    }
    if (texture)
        IDirect3DBaseTexture9_AddRef(texture);
    self->state.textures[stage] = (texture_t *)texture;
    bool same = old && texture && old->picture->made_of == ((texture_t *)texture)->picture->made_of;
    bool opaque = texture && ((texture_t *)texture)->picture->format == D3DFMT_X8R8G8B8, was = old && old->picture->format == D3DFMT_X8R8G8B8;
    self->stale |= STALE_PICTURES | (!same || opaque != was ? STALE_PIXEL : 0u);
    LeaveCriticalSection(&render9_lock);
    if (old)
        IDirect3DBaseTexture9_Release((IDirect3DBaseTexture9 *)old);
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE device_get_texture(IDirect3DDevice9Ex *raw, DWORD stage, IDirect3DBaseTexture9 **texture)
{
    SELF;
    if (stage >= STAGES || !texture)
        return D3DERR_INVALIDCALL;
    EnterCriticalSection(&render9_lock);
    *texture = (IDirect3DBaseTexture9 *)self->state.textures[stage];
    if (*texture)
        IDirect3DBaseTexture9_AddRef(*texture);
    LeaveCriticalSection(&render9_lock);
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE device_set_stage(IDirect3DDevice9Ex *raw, DWORD stage, D3DTEXTURESTAGESTATETYPE state, DWORD value)
{
    SELF;
    if (stage >= STAGES || (unsigned)state >= STAGE_STATES || self->state.stages[stage][state] == value)
        return D3D_OK;
    LOCKED(self->state.stages[stage][state] = value; self->stale |= state == D3DTSS_TEXCOORDINDEX || state == D3DTSS_TEXTURETRANSFORMFLAGS ? STALE_VERTEX : STALE_PIXEL);
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE device_set_sampler(IDirect3DDevice9Ex *raw, DWORD stage, D3DSAMPLERSTATETYPE state, DWORD value)
{
    SELF;
    if (stage >= STAGES || (unsigned)state >= SAMPLER_STATES || self->state.samplers[stage][state] == value)
        return D3D_OK;
    LOCKED(self->state.samplers[stage][state] = value; self->stale |= STALE_SAMPLERS);
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE device_draw(IDirect3DDevice9Ex *raw, D3DPRIMITIVETYPE type, UINT first, UINT count)
{
    LOCKED(render9_draw((device_t *)raw, type, first, count, false, 0, 0, 0, NULL, 0));
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE device_draw_indexed(IDirect3DDevice9Ex *raw, D3DPRIMITIVETYPE type, INT base, UINT lowest, UINT vertices, UINT first, UINT count)
{
    LOCKED(render9_draw((device_t *)raw, type, first, count, true, base, lowest, vertices, NULL, 0));
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE device_draw_data(IDirect3DDevice9Ex *raw, D3DPRIMITIVETYPE type, UINT count, const void *data, UINT stride)
{
    LOCKED(render9_draw((device_t *)raw, type, 0, count, false, 0, 0, 0, data, stride));
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE device_format(IDirect3DDevice9Ex *raw, DWORD format)
{
    SELF;
    if (self->state.format != format)
        LOCKED(self->state.format = format; self->stale |= STALE_VERTEX | STALE_PIPELINE);
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE device_read_format(IDirect3DDevice9Ex *raw, DWORD *format)
{
    SELF;
    *format = self->state.format;
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE device_no_shader(IDirect3DDevice9Ex *raw, IDirect3DVertexShader9 *shader)
{
    (void)raw;
    if (shader)
        render9_stop("a vertex shader is set");
    return D3D_OK;
}

static void hold_buffer(buffer_t **place, buffer_t *buffer)
{
    buffer_t *old = *place;
    if (old == buffer)
        return;
    if (buffer)
        IDirect3DVertexBuffer9_AddRef((IDirect3DVertexBuffer9 *)buffer);
    *place = buffer;
    if (old)
        IDirect3DVertexBuffer9_Release((IDirect3DVertexBuffer9 *)old);
}

static HRESULT STDMETHODCALLTYPE device_stream(IDirect3DDevice9Ex *raw, UINT number, IDirect3DVertexBuffer9 *buffer, UINT offset, UINT stride)
{
    SELF;
    if (number)
        return buffer ? D3DERR_INVALIDCALL : D3D_OK;
    LOCKED(hold_buffer(&self->state.vertices, (buffer_t *)buffer); self->state.offset = offset; self->state.stride = stride);
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE device_set_indices(IDirect3DDevice9Ex *raw, IDirect3DIndexBuffer9 *buffer)
{
    SELF;
    LOCKED(hold_buffer(&self->state.indices, (buffer_t *)buffer));
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE device_shader(IDirect3DDevice9Ex *raw, const DWORD *code, IDirect3DPixelShader9 **shader)
{
    return give(shader_create((device_t *)raw, code), (void **)shader);
}

static HRESULT STDMETHODCALLTYPE device_set_shader(IDirect3DDevice9Ex *raw, IDirect3DPixelShader9 *shader)
{
    SELF;
    shader_t *old = self->state.shader;
    if (old == (shader_t *)shader)
        return D3D_OK;
    if (shader)
        IDirect3DPixelShader9_AddRef(shader);
    LOCKED(self->state.shader = (shader_t *)shader; self->stale |= STALE_PIXEL);
    if (old)
        IDirect3DPixelShader9_Release((IDirect3DPixelShader9 *)old);
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE device_no_query(IDirect3DDevice9Ex *raw, D3DQUERYTYPE type, IDirect3DQuery9 **query)
{
    (void)raw;
    (void)type;
    if (query)
        *query = NULL;
    return D3DERR_NOTAVAILABLE;
}

#pragma code_seg()

static void STDMETHODCALLTYPE device_ramp(IDirect3DDevice9Ex *raw, UINT chain, DWORD flags, const D3DGAMMARAMP *ramp)
{
    (void)raw;
    (void)chain;
    (void)flags;
    LOCKED(curve_set(ramp));
}

static HRESULT STDMETHODCALLTYPE device_present(IDirect3DDevice9Ex *raw, const RECT *source, const RECT *target, HWND window, const RGNDATA *region)
{
    bool ok;
    (void)source;
    (void)target;
    (void)window;
    (void)region;
    LOCKED(ok = render9_show((device_t *)raw));
    return ok ? D3D_OK : D3DERR_DEVICELOST;
}

static HRESULT size_up(device_t *device, D3DPRESENT_PARAMETERS *parameters)
{
    IDirect3DSurface9 *back, *depth = NULL;
    RECT area = {0};
    GetClientRect(parameters->hDeviceWindow ? parameters->hDeviceWindow : device->window, &area);
    if (!parameters->BackBufferWidth || !parameters->BackBufferHeight) {
        parameters->BackBufferWidth = (UINT)SDL_max(area.right, 1);
        parameters->BackBufferHeight = (UINT)SDL_max(area.bottom, 1);
    }
    if (parameters->BackBufferFormat == D3DFMT_UNKNOWN)
        parameters->BackBufferFormat = D3DFMT_X8R8G8B8;
    if (!render9_window(parameters->hDeviceWindow ? parameters->hDeviceWindow : device->window, parameters->PresentationInterval != D3DPRESENT_INTERVAL_IMMEDIATE)) {
        log_line("our renderer cannot use the window: %s", SDL_GetError());
        return D3DERR_NOTAVAILABLE;
    }
    HRESULT result = make_surface(device, parameters->BackBufferWidth, parameters->BackBufferHeight, parameters->BackBufferFormat, D3DPOOL_DEFAULT, parameters->MultiSampleType, true, false, &back);
    if (SUCCEEDED(result) && parameters->EnableAutoDepthStencil)
        result = make_surface(device, parameters->BackBufferWidth, parameters->BackBufferHeight, D3DFMT_D24S8, D3DPOOL_DEFAULT, parameters->MultiSampleType, false, true, &depth);
    if (FAILED(result))
        return result;
    hold(&device->back, (surface_t *)back);
    IDirect3DSurface9_Release(back);
    hold(&device->depth, (surface_t *)depth);
    if (depth)
        IDirect3DSurface9_Release(depth);
    device->parameters = *parameters;
    return device_set_target((IDirect3DDevice9Ex *)device, 0, back);
}

static HRESULT STDMETHODCALLTYPE device_reset(IDirect3DDevice9Ex *raw, D3DPRESENT_PARAMETERS *parameters)
{
    HRESULT result;
    LOCKED(result = size_up((device_t *)raw, parameters));
    return result;
}

static HRESULT make_device(IDirect3D9Ex *parent, HWND window, DWORD flags, D3DPRESENT_PARAMETERS *parameters, IDirect3DDevice9Ex **created)
{
    static IDirect3DDevice9ExVtbl table;
    static device_t device;
    render9_fill(&table, sizeof table / sizeof(void *));
    table.QueryInterface = device_query;
    table.AddRef = device_add;
    table.Release = device_release;
    table.TestCooperativeLevel = device_level;
    table.GetAvailableTextureMem = device_memory;
    table.EvictManagedResources = device_level;
    table.GetDirect3D = device_parent;
    table.GetDeviceCaps = device_abilities;
    table.GetDisplayMode = device_mode;
    table.GetCreationParameters = device_creation;
    table.GetNumberOfSwapChains = device_chains;
    table.Reset = device_reset;
    table.Present = device_present;
    table.SetGammaRamp = device_ramp;
    table.GetBackBuffer = device_back;
    table.CreateTexture = device_texture;
    table.CreateVertexBuffer = device_vertices;
    table.CreateIndexBuffer = device_indices;
    table.CreateRenderTarget = device_target;
    table.CreateDepthStencilSurface = device_depth;
    table.UpdateTexture = device_update;
    table.GetRenderTargetData = device_read;
    table.StretchRect = device_stretch;
    table.CreateOffscreenPlainSurface = device_plain;
    table.SetRenderTarget = device_set_target;
    table.GetRenderTarget = device_get_target;
    table.SetDepthStencilSurface = device_set_depth;
    table.GetDepthStencilSurface = device_get_depth;
    table.BeginScene = device_level;
    table.EndScene = device_level;
    table.Clear = device_clear;
    table.SetTransform = device_set_transform;
    table.GetTransform = device_get_transform;
    table.SetViewport = device_set_view;
    table.GetViewport = device_get_view;
    table.SetMaterial = device_material;
    table.SetLight = device_light;
    table.LightEnable = device_light_on;
    table.SetClipPlane = device_plane;
    table.SetRenderState = device_set_state;
    table.GetRenderState = device_get_state;
    table.CreateStateBlock = device_block;
    table.BeginStateBlock = device_begin_block;
    table.EndStateBlock = device_end_block;
    table.GetTexture = device_get_texture;
    table.SetTexture = device_set_texture;
    table.SetTextureStageState = device_set_stage;
    table.SetSamplerState = device_set_sampler;
    table.DrawPrimitive = device_draw;
    table.DrawIndexedPrimitive = device_draw_indexed;
    table.DrawPrimitiveUP = device_draw_data;
    table.SetFVF = device_format;
    table.GetFVF = device_read_format;
    table.SetVertexShader = device_no_shader;
    table.SetStreamSource = device_stream;
    table.SetIndices = device_set_indices;
    table.CreatePixelShader = device_shader;
    table.SetPixelShader = device_set_shader;
    table.CreateQuery = device_no_query;
    device = (device_t){.table = &table, .references = 1, .parent = parent, .window = window, .creation = {D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window, flags}, .stale = STALE_ALL};
    usual_state(&device.state);
    HRESULT result = size_up(&device, parameters);
#ifndef SR_PORTABLE
    unsigned precision;
    if (!(flags & D3DCREATE_FPU_PRESERVE))
        _controlfp_s(&precision, _PC_24, _MCW_PC);
#endif
    if (SUCCEEDED(result))
        *created = (IDirect3DDevice9Ex *)&device;
    return result;
}

static HRESULT STDMETHODCALLTYPE parent_query(IDirect3D9Ex *raw, REFIID id, void **object)
{
    (void)id;
    *object = raw;
    return S_OK;
}

static ULONG STDMETHODCALLTYPE parent_count(IDirect3D9Ex *raw)
{
    (void)raw;
    return 1;
}

static UINT STDMETHODCALLTYPE parent_adapters(IDirect3D9Ex *raw)
{
    (void)raw;
    return 1;
}

static HRESULT STDMETHODCALLTYPE parent_identity(IDirect3D9Ex *raw, UINT adapter, DWORD flags, D3DADAPTER_IDENTIFIER9 *identity)
{
    (void)raw;
    (void)adapter;
    (void)flags;
    memset(identity, 0, sizeof *identity);
    SDL_strlcpy(identity->Description, graphics_name(), sizeof identity->Description);
    SDL_strlcpy(identity->Driver, SDL_GetGPUDeviceDriver(render9_gpu), sizeof identity->Driver);
    identity->VendorId = TRUSTED_MAKER;
    SDL_strlcpy(identity->DeviceName, "\\\\.\\DISPLAY1", sizeof identity->DeviceName);
    return D3D_OK;
}

static D3DDISPLAYMODE mode_of(const SDL_DisplayMode *mode)
{
    return (D3DDISPLAYMODE){(UINT)((float)mode->w * mode->pixel_density), (UINT)((float)mode->h * mode->pixel_density), (UINT)(mode->refresh_rate + 0.5f), D3DFMT_X8R8G8B8};
}

static HRESULT STDMETHODCALLTYPE parent_mode(IDirect3D9Ex *raw, UINT adapter, D3DDISPLAYMODE *mode)
{
    const SDL_DisplayMode *found = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
    (void)raw;
    (void)adapter;
    if (!found)
        return D3DERR_NOTAVAILABLE;
    *mode = mode_of(found);
    return D3D_OK;
}

static UINT find_modes(D3DDISPLAYMODE *modes)
{
    int found = 0;
    UINT count = 0;
    SDL_DisplayMode **all = SDL_GetFullscreenDisplayModes(SDL_GetPrimaryDisplay(), &found);
    for (int i = 0; all && i < found && count < MODES; i++)
        modes[count++] = mode_of(all[found - 1 - i]);
    SDL_free(all);
    return count;
}

static UINT STDMETHODCALLTYPE parent_modes(IDirect3D9Ex *raw, UINT adapter, D3DFORMAT format)
{
    static D3DDISPLAYMODE modes[MODES];
    (void)raw;
    (void)adapter;
    return format == D3DFMT_X8R8G8B8 ? find_modes(modes) : 0;
}

static HRESULT STDMETHODCALLTYPE parent_mode_at(IDirect3D9Ex *raw, UINT adapter, D3DFORMAT format, UINT number, D3DDISPLAYMODE *mode)
{
    static D3DDISPLAYMODE modes[MODES];
    (void)raw;
    (void)adapter;
    if (format != D3DFMT_X8R8G8B8 || number >= find_modes(modes))
        return D3DERR_INVALIDCALL;
    *mode = modes[number];
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE parent_type(IDirect3D9Ex *raw, UINT adapter, D3DDEVTYPE type, D3DFORMAT display, D3DFORMAT back, BOOL windowed)
{
    (void)raw;
    (void)adapter;
    (void)windowed;
    return type == D3DDEVTYPE_HAL && display == D3DFMT_X8R8G8B8 && (back == D3DFMT_X8R8G8B8 || back == D3DFMT_A8R8G8B8 || back == D3DFMT_UNKNOWN) ? D3D_OK : D3DERR_NOTAVAILABLE;
}

static HRESULT STDMETHODCALLTYPE parent_format(IDirect3D9Ex *raw, UINT adapter, D3DDEVTYPE type, D3DFORMAT display, DWORD usage, D3DRESOURCETYPE resource, D3DFORMAT format)
{
    (void)raw;
    (void)adapter;
    (void)type;
    (void)display;
    bool depth = format == D3DFMT_D24S8 || format == D3DFMT_D24X8 || format == D3DFMT_D16, wanted = usage & D3DUSAGE_DEPTHSTENCIL, target = usage & D3DUSAGE_RENDERTARGET;
    if (picture_kind(format) == SDL_GPU_TEXTUREFORMAT_INVALID || depth != wanted || usage & D3DUSAGE_AUTOGENMIPMAP || resource == D3DRTYPE_CUBETEXTURE || resource == D3DRTYPE_VOLUMETEXTURE)
        return D3DERR_NOTAVAILABLE;
    return target && format != D3DFMT_A8R8G8B8 && format != D3DFMT_X8R8G8B8 ? D3DERR_NOTAVAILABLE : D3D_OK;
}

static HRESULT STDMETHODCALLTYPE parent_samples(IDirect3D9Ex *raw, UINT adapter, D3DDEVTYPE type, D3DFORMAT format, BOOL windowed, D3DMULTISAMPLE_TYPE samples, DWORD *levels)
{
    (void)raw;
    (void)adapter;
    (void)type;
    (void)format;
    (void)windowed;
    if (levels)
        *levels = 1;
    return samples == D3DMULTISAMPLE_NONE || render9_samples((int)samples) == (int)samples ? D3D_OK : D3DERR_NOTAVAILABLE;
}

static HRESULT STDMETHODCALLTYPE parent_match(IDirect3D9Ex *raw, UINT adapter, D3DDEVTYPE type, D3DFORMAT display, D3DFORMAT target, D3DFORMAT depth)
{
    (void)raw;
    (void)adapter;
    (void)type;
    (void)display;
    (void)target;
    return depth == D3DFMT_D24S8 || depth == D3DFMT_D24X8 || depth == D3DFMT_D16 ? D3D_OK : D3DERR_NOTAVAILABLE;
}

static HRESULT STDMETHODCALLTYPE parent_abilities(IDirect3D9Ex *raw, UINT adapter, D3DDEVTYPE type, D3DCAPS9 *abilities)
{
    const DWORD filters = D3DPTFILTERCAPS_MINFPOINT | D3DPTFILTERCAPS_MINFLINEAR | D3DPTFILTERCAPS_MINFANISOTROPIC | D3DPTFILTERCAPS_MIPFPOINT | D3DPTFILTERCAPS_MIPFLINEAR | D3DPTFILTERCAPS_MAGFPOINT | D3DPTFILTERCAPS_MAGFLINEAR;
    (void)raw;
    (void)adapter;
    (void)type;
    *abilities = (D3DCAPS9){
        .DeviceType = D3DDEVTYPE_HAL, .Caps2 = D3DCAPS2_DYNAMICTEXTURES | D3DCAPS2_FULLSCREENGAMMA, .Caps3 = D3DCAPS3_ALPHA_FULLSCREEN_FLIP_OR_DISCARD | D3DCAPS3_COPY_TO_VIDMEM | D3DCAPS3_COPY_TO_SYSTEMMEM,
        .PresentationIntervals = D3DPRESENT_INTERVAL_ONE | D3DPRESENT_INTERVAL_IMMEDIATE, .CursorCaps = D3DCURSORCAPS_COLOR,
        .DevCaps = D3DDEVCAPS_EXECUTESYSTEMMEMORY | D3DDEVCAPS_EXECUTEVIDEOMEMORY | D3DDEVCAPS_TLVERTEXSYSTEMMEMORY | D3DDEVCAPS_TLVERTEXVIDEOMEMORY | D3DDEVCAPS_TEXTUREVIDEOMEMORY | D3DDEVCAPS_DRAWPRIMTLVERTEX |
                   D3DDEVCAPS_CANRENDERAFTERFLIP | D3DDEVCAPS_TEXTURENONLOCALVIDMEM | D3DDEVCAPS_DRAWPRIMITIVES2 | D3DDEVCAPS_DRAWPRIMITIVES2EX | D3DDEVCAPS_HWTRANSFORMANDLIGHT | D3DDEVCAPS_HWRASTERIZATION | D3DDEVCAPS_PUREDEVICE,
        .PrimitiveMiscCaps = D3DPMISCCAPS_MASKZ | D3DPMISCCAPS_CULLNONE | D3DPMISCCAPS_CULLCW | D3DPMISCCAPS_CULLCCW | D3DPMISCCAPS_BLENDOP,
        .RasterCaps = D3DPRASTERCAPS_FOGVERTEX | D3DPRASTERCAPS_FOGRANGE | D3DPRASTERCAPS_ANISOTROPY | D3DPRASTERCAPS_ZTEST | D3DPRASTERCAPS_SCISSORTEST,
        .ZCmpCaps = 255, .SrcBlendCaps = 0x1FFF, .DestBlendCaps = 0x1FFF, .AlphaCmpCaps = D3DPCMPCAPS_GREATEREQUAL | D3DPCMPCAPS_ALWAYS, .ShadeCaps = 0x84208,
        .TextureCaps = D3DPTEXTURECAPS_PERSPECTIVE | D3DPTEXTURECAPS_ALPHA | D3DPTEXTURECAPS_PROJECTED | D3DPTEXTURECAPS_MIPMAP,
        .TextureFilterCaps = filters, .TextureAddressCaps = D3DPTADDRESSCAPS_WRAP | D3DPTADDRESSCAPS_MIRROR | D3DPTADDRESSCAPS_CLAMP | D3DPTADDRESSCAPS_INDEPENDENTUV,
        .MaxTextureWidth = 16384, .MaxTextureHeight = 16384, .MaxVolumeExtent = 0, .MaxTextureRepeat = 8192, .MaxTextureAspectRatio = 16384, .MaxAnisotropy = 16, .MaxVertexW = 1e10f,
        .GuardBandLeft = -1e8f, .GuardBandTop = -1e8f, .GuardBandRight = 1e8f, .GuardBandBottom = 1e8f, .StencilCaps = 0x1FF,
        .FVFCaps = 8 | D3DFVFCAPS_PSIZE, .TextureOpCaps = D3DTEXOPCAPS_DISABLE | D3DTEXOPCAPS_SELECTARG1 | D3DTEXOPCAPS_SELECTARG2 | D3DTEXOPCAPS_MODULATE | D3DTEXOPCAPS_MODULATE2X | D3DTEXOPCAPS_MODULATE4X |
        D3DTEXOPCAPS_ADD | D3DTEXOPCAPS_BUMPENVMAP, .MaxTextureBlendStages = 8, .MaxSimultaneousTextures = 8, .VertexProcessingCaps = D3DVTXPCAPS_TEXGEN | D3DVTXPCAPS_MATERIALSOURCE7 | D3DVTXPCAPS_DIRECTIONALLIGHTS |
        D3DVTXPCAPS_POSITIONALLIGHTS | D3DVTXPCAPS_LOCALVIEWER, .MaxActiveLights = 8, .MaxUserClipPlanes = 6, .MaxPointSize = 256.0f, .MaxPrimitiveCount = 0x555555, .MaxVertexIndex = 0xFFFFFF, .MaxStreams = 16,
        .MaxStreamStride = 508, .VertexShaderVersion = D3DVS_VERSION(3, 0), .MaxVertexShaderConst = 256, .PixelShaderVersion = D3DPS_VERSION(3, 0), .PixelShader1xMaxValue = 65504.0f, .NumberOfAdaptersInGroup = 1,
        .DeclTypes = 0x30F, .NumSimultaneousRTs = 1, .StretchRectFilterCaps = filters & ~(DWORD)D3DPTFILTERCAPS_MINFANISOTROPIC,
        .PS20Caps = {.Caps = 31, .DynamicFlowControlDepth = 24, .NumTemps = 32, .StaticFlowControlDepth = 4, .NumInstructionSlots = 512}, .VS20Caps = {.Caps = 1, .DynamicFlowControlDepth = 24, .NumTemps = 32, .StaticFlowControlDepth = 4},
        .MaxVShaderInstructionsExecuted = 65535, .MaxPShaderInstructionsExecuted = 65535, .MaxVertexShader30InstructionSlots = 4096, .MaxPixelShader30InstructionSlots = 4096};
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE parent_device(IDirect3D9Ex *raw, UINT adapter, D3DDEVTYPE type, HWND window, DWORD flags, D3DPRESENT_PARAMETERS *parameters, IDirect3DDevice9 **device)
{
    (void)adapter;
    (void)type;
    return make_device(raw, window, flags, parameters, (IDirect3DDevice9Ex **)device);
}

IDirect3D9Ex *render9_create(const char *driver)
{
    static IDirect3D9ExVtbl table;
    static IDirect3D9Ex parent;
    InitializeCriticalSectionAndSpinCount(&render9_lock, 4000);
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO) || !render9_start(driver)) {
        log_line("our renderer does not start with %s: %s", driver, SDL_GetError());
        return NULL;
    }
    render9_fill(&table, sizeof table / sizeof(void *));
    table.QueryInterface = parent_query;
    table.AddRef = parent_count;
    table.Release = parent_count;
    table.GetAdapterCount = parent_adapters;
    table.GetAdapterIdentifier = parent_identity;
    table.GetAdapterModeCount = parent_modes;
    table.EnumAdapterModes = parent_mode_at;
    table.GetAdapterDisplayMode = parent_mode;
    table.CheckDeviceType = parent_type;
    table.CheckDeviceFormat = parent_format;
    table.CheckDeviceMultiSampleType = parent_samples;
    table.CheckDepthStencilMatch = parent_match;
    table.GetDeviceCaps = parent_abilities;
    table.CreateDevice = parent_device;
    parent.lpVtbl = &table;
    active = true;
    log_line("our renderer uses %s", SDL_GetGPUDeviceDriver(render9_gpu));
    return &parent;
}
