#define COBJMACROS
#include "objects.h"

#include <SDL3/SDL.h>
#include <d3d9.h>
#include <string.h>
#include <windows.h>

#include "direct3d.h"
#include "shim.h"

#define SLOTS 140
#define GIVE(kind, i, call) \
    void *made = NULL; \
    HRESULT result = call; \
    if (A32(i)) \
        MEM32(A32(i)) = SUCCEEDED(result) ? guest_object(kind, made) : 0; \
    RETURN(result)

typedef struct {
    uint32_t hWnd, pBits;
} locked_t;

typedef struct {
    UINT width, height;
    D3DFORMAT format;
    UINT buffers;
    D3DMULTISAMPLE_TYPE samples;
    DWORD quality;
    D3DSWAPEFFECT effect;
    uint32_t window;
    BOOL windowed, depth;
    D3DFORMAT depth_format;
    DWORD flags;
    UINT rate, interval;
} present_t;

static D3DPRESENT_PARAMETERS read_present(const present_t *from)
{
    return (D3DPRESENT_PARAMETERS){from->width, from->height, from->format, from->buffers, from->samples, from->quality, from->effect, (HWND)(uintptr_t)from->window,
                                   from->windowed, from->depth, from->depth_format, from->flags, from->rate, from->interval};
}

static void write_present(present_t *to, const D3DPRESENT_PARAMETERS *from)
{
    *to = (present_t){from->BackBufferWidth, from->BackBufferHeight, from->BackBufferFormat, from->BackBufferCount, from->MultiSampleType, from->MultiSampleQuality, from->SwapEffect,
                      (uint32_t)(uintptr_t)from->hDeviceWindow, from->Windowed, from->EnableAutoDepthStencil, from->AutoDepthStencilFormat, from->Flags, from->FullScreen_RefreshRateInHz,
                      from->PresentationInterval};
}

static uint32_t lock_result(HRESULT result, const D3DLOCKED_RECT *locked, uint32_t place)
{
    uint32_t *out = guest_pointer(place);
    out[0] = SUCCEEDED(result) ? (uint32_t)locked->Pitch : 0;
    out[1] = SUCCEEDED(result) ? guest_address(locked->pBits) : 0;
    return (uint32_t)result;
}

#define COMMON(name) \
    METHOD(name, AddRef, 1) \
    { \
        RETURN(IUnknown_AddRef((IUnknown *)SELF)); \
    } \
    METHOD(name, Release, 1) \
    { \
        void *self = SELF; \
        ULONG left = IUnknown_Release((IUnknown *)self); \
        if (!left) \
            guest_object_gone(self); \
        RETURN(left); \
    }

COMMON(object)

static uint32_t find_interface(guest_kind_t kind, uint32_t place)
{
    IUnknown_AddRef((IUnknown *)SELF);
    MEM32(place) = guest_object(kind, SELF);
    return S_OK;
}

#define DIRECT3D ((IDirect3D9 *)SELF)

METHOD(direct3d, QueryInterface, 3)
{
    RETURN(find_interface(GUEST_DIRECT3D, A32(2)));
}

METHOD(direct3d, GetAdapterCount, 1)
{
    RETURN(IDirect3D9_GetAdapterCount(DIRECT3D));
}

METHOD(direct3d, GetAdapterIdentifier, 4)
{
    D3DADAPTER_IDENTIFIER9 identity;
    HRESULT result = IDirect3D9_GetAdapterIdentifier(DIRECT3D, A32(1), A32(2), &identity);
    memcpy(APTR(3), &identity, offsetof(D3DADAPTER_IDENTIFIER9, WHQLLevel) + sizeof identity.WHQLLevel);
    RETURN(result);
}

METHOD(direct3d, GetAdapterModeCount, 3)
{
    RETURN(IDirect3D9_GetAdapterModeCount(DIRECT3D, A32(1), A32(2)));
}

METHOD(direct3d, EnumAdapterModes, 5)
{
    RETURN(IDirect3D9_EnumAdapterModes(DIRECT3D, A32(1), A32(2), A32(3), APTR(4)));
}

METHOD(direct3d, GetAdapterDisplayMode, 3)
{
    RETURN(IDirect3D9_GetAdapterDisplayMode(DIRECT3D, A32(1), APTR(2)));
}

METHOD(direct3d, CheckDeviceType, 6)
{
    RETURN(IDirect3D9_CheckDeviceType(DIRECT3D, A32(1), A32(2), A32(3), A32(4), A32(5)));
}

METHOD(direct3d, CheckDeviceFormat, 7)
{
    RETURN(IDirect3D9_CheckDeviceFormat(DIRECT3D, A32(1), A32(2), A32(3), A32(4), A32(5), A32(6)));
}

METHOD(direct3d, CheckDeviceMultiSampleType, 7)
{
    RETURN(IDirect3D9_CheckDeviceMultiSampleType(DIRECT3D, A32(1), A32(2), A32(3), A32(4), A32(5), APTR(6)));
}

METHOD(direct3d, CheckDepthStencilMatch, 6)
{
    RETURN(IDirect3D9_CheckDepthStencilMatch(DIRECT3D, A32(1), A32(2), A32(3), A32(4), A32(5)));
}

METHOD(direct3d, GetDeviceCaps, 4)
{
    RETURN(IDirect3D9_GetDeviceCaps(DIRECT3D, A32(1), A32(2), APTR(3)));
}

METHOD(direct3d, CreateDevice, 7)
{
    D3DPRESENT_PARAMETERS parameters = read_present(APTR(5));
    IDirect3DDevice9 *made = NULL;
    HRESULT result = IDirect3D9_CreateDevice(DIRECT3D, A32(1), A32(2), (HWND)(uintptr_t)A32(3), A32(4), &parameters, &made);
    write_present(APTR(5), &parameters);
    MEM32(A32(6)) = SUCCEEDED(result) ? guest_object(GUEST_DEVICE, made) : 0;
    RETURN(result);
}

#define DEVICE ((IDirect3DDevice9 *)SELF)

METHOD(device, QueryInterface, 3)
{
    RETURN(find_interface(GUEST_DEVICE, A32(2)));
}

METHOD(device, TestCooperativeLevel, 1)
{
    RETURN(IDirect3DDevice9_TestCooperativeLevel(DEVICE));
}

METHOD(device, GetAvailableTextureMem, 1)
{
    RETURN(IDirect3DDevice9_GetAvailableTextureMem(DEVICE));
}

METHOD(device, EvictManagedResources, 1)
{
    RETURN(IDirect3DDevice9_EvictManagedResources(DEVICE));
}

METHOD(device, GetDirect3D, 2)
{
    GIVE(GUEST_DIRECT3D, 1, IDirect3DDevice9_GetDirect3D(DEVICE, (IDirect3D9 **)&made));
}

METHOD(device, GetDeviceCaps, 2)
{
    RETURN(IDirect3DDevice9_GetDeviceCaps(DEVICE, APTR(1)));
}

METHOD(device, GetDisplayMode, 3)
{
    RETURN(IDirect3DDevice9_GetDisplayMode(DEVICE, A32(1), APTR(2)));
}

METHOD(device, GetCreationParameters, 2)
{
    D3DDEVICE_CREATION_PARAMETERS made;
    HRESULT result = IDirect3DDevice9_GetCreationParameters(DEVICE, &made);
    uint32_t *out = APTR(1);
    out[0] = made.AdapterOrdinal;
    out[1] = made.DeviceType;
    out[2] = (uint32_t)(uintptr_t)made.hFocusWindow;
    out[3] = made.BehaviorFlags;
    RETURN(result);
}

METHOD(device, GetNumberOfSwapChains, 1)
{
    RETURN(IDirect3DDevice9_GetNumberOfSwapChains(DEVICE));
}

METHOD(device, Reset, 2)
{
    D3DPRESENT_PARAMETERS parameters = read_present(APTR(1));
    HRESULT result = IDirect3DDevice9_Reset(DEVICE, &parameters);
    write_present(APTR(1), &parameters);
    RETURN(result);
}

METHOD(device, Present, 5)
{
    IDirect3DDevice9 *shown = DEVICE;
    int depth = mach_release();
    HRESULT result = IDirect3DDevice9_Present(shown, NULL, NULL, NULL, NULL);
    mach_reacquire(depth);
    RETURN(result);
}

METHOD(device, SetGammaRamp, 4)
{
    IDirect3DDevice9_SetGammaRamp(DEVICE, A32(1), A32(2), APTR(3));
    RETURN(0);
}

METHOD(device, GetBackBuffer, 5)
{
    GIVE(GUEST_SURFACE, 4, IDirect3DDevice9_GetBackBuffer(DEVICE, A32(1), A32(2), A32(3), (IDirect3DSurface9 **)&made));
}

METHOD(device, CreateTexture, 9)
{
    GIVE(GUEST_TEXTURE, 7, IDirect3DDevice9_CreateTexture(DEVICE, A32(1), A32(2), A32(3), A32(4), A32(5), A32(6), (IDirect3DTexture9 **)&made, NULL));
}

METHOD(device, CreateVertexBuffer, 7)
{
    GIVE(GUEST_VERTICES, 5, IDirect3DDevice9_CreateVertexBuffer(DEVICE, A32(1), A32(2), A32(3), A32(4), (IDirect3DVertexBuffer9 **)&made, NULL));
}

METHOD(device, CreateIndexBuffer, 7)
{
    GIVE(GUEST_INDICES, 5, IDirect3DDevice9_CreateIndexBuffer(DEVICE, A32(1), A32(2), A32(3), A32(4), (IDirect3DIndexBuffer9 **)&made, NULL));
}

METHOD(device, CreateRenderTarget, 9)
{
    GIVE(GUEST_SURFACE, 7, IDirect3DDevice9_CreateRenderTarget(DEVICE, A32(1), A32(2), A32(3), A32(4), A32(5), (BOOL)A32(6), (IDirect3DSurface9 **)&made, NULL));
}

METHOD(device, CreateDepthStencilSurface, 9)
{
    GIVE(GUEST_SURFACE, 7, IDirect3DDevice9_CreateDepthStencilSurface(DEVICE, A32(1), A32(2), A32(3), A32(4), A32(5), (BOOL)A32(6), (IDirect3DSurface9 **)&made, NULL));
}

METHOD(device, UpdateTexture, 3)
{
    RETURN(IDirect3DDevice9_UpdateTexture(DEVICE, OBJECT(1), OBJECT(2)));
}

METHOD(device, GetRenderTargetData, 3)
{
    RETURN(IDirect3DDevice9_GetRenderTargetData(DEVICE, OBJECT(1), OBJECT(2)));
}

METHOD(device, StretchRect, 6)
{
    RETURN(IDirect3DDevice9_StretchRect(DEVICE, OBJECT(1), APTR(2), OBJECT(3), APTR(4), A32(5)));
}

METHOD(device, CreateOffscreenPlainSurface, 7)
{
    GIVE(GUEST_SURFACE, 5, IDirect3DDevice9_CreateOffscreenPlainSurface(DEVICE, A32(1), A32(2), A32(3), A32(4), (IDirect3DSurface9 **)&made, NULL));
}

METHOD(device, SetRenderTarget, 3)
{
    RETURN(IDirect3DDevice9_SetRenderTarget(DEVICE, A32(1), OBJECT(2)));
}

METHOD(device, GetRenderTarget, 3)
{
    GIVE(GUEST_SURFACE, 2, IDirect3DDevice9_GetRenderTarget(DEVICE, A32(1), (IDirect3DSurface9 **)&made));
}

METHOD(device, SetDepthStencilSurface, 2)
{
    RETURN(IDirect3DDevice9_SetDepthStencilSurface(DEVICE, OBJECT(1)));
}

METHOD(device, GetDepthStencilSurface, 2)
{
    GIVE(GUEST_SURFACE, 1, IDirect3DDevice9_GetDepthStencilSurface(DEVICE, (IDirect3DSurface9 **)&made));
}

METHOD(device, BeginScene, 1)
{
    RETURN(IDirect3DDevice9_BeginScene(DEVICE));
}

METHOD(device, EndScene, 1)
{
    RETURN(IDirect3DDevice9_EndScene(DEVICE));
}

METHOD(device, Clear, 7)
{
    RETURN(IDirect3DDevice9_Clear(DEVICE, A32(1), APTR(2), A32(3), A32(4), FLOAT_AT(5), A32(6)));
}

METHOD(device, SetTransform, 3)
{
    RETURN(IDirect3DDevice9_SetTransform(DEVICE, A32(1), APTR(2)));
}

METHOD(device, GetTransform, 3)
{
    RETURN(IDirect3DDevice9_GetTransform(DEVICE, A32(1), APTR(2)));
}

METHOD(device, SetViewport, 2)
{
    RETURN(IDirect3DDevice9_SetViewport(DEVICE, APTR(1)));
}

METHOD(device, GetViewport, 2)
{
    RETURN(IDirect3DDevice9_GetViewport(DEVICE, APTR(1)));
}

METHOD(device, SetMaterial, 2)
{
    RETURN(IDirect3DDevice9_SetMaterial(DEVICE, APTR(1)));
}

METHOD(device, SetLight, 3)
{
    RETURN(IDirect3DDevice9_SetLight(DEVICE, A32(1), APTR(2)));
}

METHOD(device, LightEnable, 3)
{
    RETURN(IDirect3DDevice9_LightEnable(DEVICE, A32(1), (BOOL)A32(2)));
}

METHOD(device, SetClipPlane, 3)
{
    RETURN(IDirect3DDevice9_SetClipPlane(DEVICE, A32(1), APTR(2)));
}

METHOD(device, SetRenderState, 3)
{
    RETURN(IDirect3DDevice9_SetRenderState(DEVICE, A32(1), A32(2)));
}

METHOD(device, GetRenderState, 3)
{
    DWORD value = 0;
    HRESULT result = IDirect3DDevice9_GetRenderState(DEVICE, A32(1), &value);
    MEM32(A32(2)) = value;
    RETURN(result);
}

METHOD(device, CreateStateBlock, 3)
{
    GIVE(GUEST_BLOCK, 2, IDirect3DDevice9_CreateStateBlock(DEVICE, A32(1), (IDirect3DStateBlock9 **)&made));
}

METHOD(device, BeginStateBlock, 1)
{
    RETURN(IDirect3DDevice9_BeginStateBlock(DEVICE));
}

METHOD(device, EndStateBlock, 2)
{
    GIVE(GUEST_BLOCK, 1, IDirect3DDevice9_EndStateBlock(DEVICE, (IDirect3DStateBlock9 **)&made));
}

METHOD(device, SetTexture, 3)
{
    RETURN(IDirect3DDevice9_SetTexture(DEVICE, A32(1), OBJECT(2)));
}

METHOD(device, SetTextureStageState, 4)
{
    RETURN(IDirect3DDevice9_SetTextureStageState(DEVICE, A32(1), A32(2), A32(3)));
}

METHOD(device, SetSamplerState, 4)
{
    RETURN(IDirect3DDevice9_SetSamplerState(DEVICE, A32(1), A32(2), A32(3)));
}

METHOD(device, DrawPrimitive, 4)
{
    RETURN(IDirect3DDevice9_DrawPrimitive(DEVICE, A32(1), A32(2), A32(3)));
}

METHOD(device, DrawIndexedPrimitive, 7)
{
    RETURN(IDirect3DDevice9_DrawIndexedPrimitive(DEVICE, A32(1), (INT)A32(2), A32(3), A32(4), A32(5), A32(6)));
}

METHOD(device, DrawPrimitiveUP, 5)
{
    RETURN(IDirect3DDevice9_DrawPrimitiveUP(DEVICE, A32(1), A32(2), APTR(3), A32(4)));
}

METHOD(device, SetFVF, 2)
{
    RETURN(IDirect3DDevice9_SetFVF(DEVICE, A32(1)));
}

METHOD(device, SetVertexShader, 2)
{
    RETURN(IDirect3DDevice9_SetVertexShader(DEVICE, OBJECT(1)));
}

METHOD(device, SetStreamSource, 5)
{
    RETURN(IDirect3DDevice9_SetStreamSource(DEVICE, A32(1), OBJECT(2), A32(3), A32(4)));
}

METHOD(device, SetIndices, 2)
{
    RETURN(IDirect3DDevice9_SetIndices(DEVICE, OBJECT(1)));
}

METHOD(device, CreatePixelShader, 3)
{
    GIVE(GUEST_SHADER, 2, IDirect3DDevice9_CreatePixelShader(DEVICE, APTR(1), (IDirect3DPixelShader9 **)&made));
}

METHOD(device, SetPixelShader, 2)
{
    RETURN(IDirect3DDevice9_SetPixelShader(DEVICE, OBJECT(1)));
}

METHOD(device, CreateQuery, 3)
{
    if (A32(2))
        MEM32(A32(2)) = 0;
    RETURN(D3DERR_NOTAVAILABLE);
}

#define RESOURCE(name, type, kind) \
    METHOD(name, QueryInterface, 3) \
    { \
        RETURN(find_interface(kind, A32(2))); \
    } \
    METHOD(name, GetDevice, 2) \
    { \
        GIVE(GUEST_DEVICE, 1, type##_GetDevice((type *)SELF, (IDirect3DDevice9 **)&made)); \
    } \
    METHOD(name, GetType, 1) \
    { \
        RETURN(type##_GetType((type *)SELF)); \
    }

RESOURCE(texture, IDirect3DTexture9, GUEST_TEXTURE)
RESOURCE(surface, IDirect3DSurface9, GUEST_SURFACE)
RESOURCE(vertices, IDirect3DVertexBuffer9, GUEST_VERTICES)
RESOURCE(indices, IDirect3DIndexBuffer9, GUEST_INDICES)

#define TEXTURE ((IDirect3DTexture9 *)SELF)

METHOD(texture, SetPriority, 2)
{
    RETURN(IDirect3DTexture9_SetPriority(TEXTURE, A32(1)));
}

METHOD(texture, GetPriority, 1)
{
    RETURN(IDirect3DTexture9_GetPriority(TEXTURE));
}

METHOD(texture, PreLoad, 1)
{
    IDirect3DTexture9_PreLoad(TEXTURE);
    RETURN(0);
}

METHOD(texture, SetLOD, 2)
{
    RETURN(IDirect3DTexture9_SetLOD(TEXTURE, A32(1)));
}

METHOD(texture, GetLOD, 1)
{
    RETURN(IDirect3DTexture9_GetLOD(TEXTURE));
}

METHOD(texture, GetLevelCount, 1)
{
    RETURN(IDirect3DTexture9_GetLevelCount(TEXTURE));
}

METHOD(texture, GenerateMipSubLevels, 1)
{
    IDirect3DTexture9_GenerateMipSubLevels(TEXTURE);
    RETURN(0);
}

METHOD(texture, GetLevelDesc, 3)
{
    RETURN(IDirect3DTexture9_GetLevelDesc(TEXTURE, A32(1), APTR(2)));
}

METHOD(texture, GetSurfaceLevel, 3)
{
    GIVE(GUEST_SURFACE, 2, IDirect3DTexture9_GetSurfaceLevel(TEXTURE, A32(1), (IDirect3DSurface9 **)&made));
}

METHOD(texture, LockRect, 5)
{
    D3DLOCKED_RECT locked = {0};
    HRESULT result = IDirect3DTexture9_LockRect(TEXTURE, A32(1), &locked, APTR(3), A32(4));
    RETURN(lock_result(result, &locked, A32(2)));
}

METHOD(texture, UnlockRect, 2)
{
    RETURN(IDirect3DTexture9_UnlockRect(TEXTURE, A32(1)));
}

METHOD(texture, AddDirtyRect, 2)
{
    RETURN(IDirect3DTexture9_AddDirtyRect(TEXTURE, APTR(1)));
}

#define SURFACE ((IDirect3DSurface9 *)SELF)

METHOD(surface, GetDesc, 2)
{
    RETURN(IDirect3DSurface9_GetDesc(SURFACE, APTR(1)));
}

METHOD(surface, LockRect, 4)
{
    D3DLOCKED_RECT locked = {0};
    HRESULT result = IDirect3DSurface9_LockRect(SURFACE, &locked, APTR(2), A32(3));
    RETURN(lock_result(result, &locked, A32(1)));
}

METHOD(surface, UnlockRect, 1)
{
    RETURN(IDirect3DSurface9_UnlockRect(SURFACE));
}

#define BUFFER(name, type) \
    METHOD(name, SetPriority, 2) \
    { \
        RETURN(type##_SetPriority((type *)SELF, A32(1))); \
    } \
    METHOD(name, PreLoad, 1) \
    { \
        type##_PreLoad((type *)SELF); \
        RETURN(0); \
    } \
    METHOD(name, Lock, 5) \
    { \
        void *data = NULL; \
        HRESULT result = type##_Lock((type *)SELF, A32(1), A32(2), &data, A32(4)); \
        MEM32(A32(3)) = SUCCEEDED(result) ? guest_address(data) : 0; \
        RETURN(result); \
    } \
    METHOD(name, Unlock, 1) \
    { \
        RETURN(type##_Unlock((type *)SELF)); \
    } \
    METHOD(name, GetDesc, 2) \
    { \
        RETURN(type##_GetDesc((type *)SELF, APTR(1))); \
    }

BUFFER(vertices, IDirect3DVertexBuffer9)
BUFFER(indices, IDirect3DIndexBuffer9)

METHOD(block, Capture, 1)
{
    RETURN(IDirect3DStateBlock9_Capture((IDirect3DStateBlock9 *)SELF));
}

METHOD(block, Apply, 1)
{
    RETURN(IDirect3DStateBlock9_Apply((IDirect3DStateBlock9 *)SELF));
}

static const method_t direct3d_methods[] = {
    FIRST(IDirect3D9, direct3d), SLOT(IDirect3D9, direct3d, GetAdapterCount), SLOT(IDirect3D9, direct3d, GetAdapterIdentifier), SLOT(IDirect3D9, direct3d, GetAdapterModeCount),
    SLOT(IDirect3D9, direct3d, EnumAdapterModes), SLOT(IDirect3D9, direct3d, GetAdapterDisplayMode), SLOT(IDirect3D9, direct3d, CheckDeviceType), SLOT(IDirect3D9, direct3d, CheckDeviceFormat),
    SLOT(IDirect3D9, direct3d, CheckDeviceMultiSampleType), SLOT(IDirect3D9, direct3d, CheckDepthStencilMatch), SLOT(IDirect3D9, direct3d, GetDeviceCaps), SLOT(IDirect3D9, direct3d, CreateDevice), {0}};

#define D(name) SLOT(IDirect3DDevice9, device, name)
static const method_t device_methods[] = {
    FIRST(IDirect3DDevice9, device), D(TestCooperativeLevel), D(GetAvailableTextureMem), D(EvictManagedResources), D(GetDirect3D), D(GetDeviceCaps), D(GetDisplayMode), D(GetCreationParameters),
    D(GetNumberOfSwapChains), D(Reset), D(Present), D(SetGammaRamp), D(GetBackBuffer), D(CreateTexture), D(CreateVertexBuffer), D(CreateIndexBuffer), D(CreateRenderTarget), D(CreateDepthStencilSurface),
    D(UpdateTexture), D(GetRenderTargetData), D(StretchRect), D(CreateOffscreenPlainSurface), D(SetRenderTarget), D(GetRenderTarget), D(SetDepthStencilSurface), D(GetDepthStencilSurface),
    D(BeginScene), D(EndScene), D(Clear), D(SetTransform), D(GetTransform), D(SetViewport), D(GetViewport), D(SetMaterial), D(SetLight), D(LightEnable), D(SetClipPlane), D(SetRenderState),
    D(GetRenderState), D(CreateStateBlock), D(BeginStateBlock), D(EndStateBlock), D(SetTexture), D(SetTextureStageState), D(SetSamplerState), D(DrawPrimitive), D(DrawIndexedPrimitive),
    D(DrawPrimitiveUP), D(SetFVF), D(SetVertexShader), D(SetStreamSource), D(SetIndices), D(CreatePixelShader), D(SetPixelShader), D(CreateQuery), {0}};

#define T(name) SLOT(IDirect3DTexture9, texture, name)
static const method_t texture_methods[] = {FIRST(IDirect3DTexture9, texture), T(GetDevice), T(GetType), T(SetPriority), T(GetPriority), T(PreLoad), T(SetLOD), T(GetLOD), T(GetLevelCount),
                                           T(GenerateMipSubLevels), T(GetLevelDesc), T(GetSurfaceLevel), T(LockRect), T(UnlockRect), T(AddDirtyRect), {0}};

#define S(name) SLOT(IDirect3DSurface9, surface, name)
static const method_t surface_methods[] = {FIRST(IDirect3DSurface9, surface), S(GetDevice), S(GetType), S(GetDesc), S(LockRect), S(UnlockRect), {0}};

#define V(name) SLOT(IDirect3DVertexBuffer9, vertices, name)
static const method_t vertices_methods[] = {FIRST(IDirect3DVertexBuffer9, vertices), V(GetDevice), V(GetType), V(SetPriority), V(PreLoad), V(Lock), V(Unlock), V(GetDesc), {0}};

#define I(name) SLOT(IDirect3DIndexBuffer9, indices, name)
static const method_t indices_methods[] = {FIRST(IDirect3DIndexBuffer9, indices), I(GetDevice), I(GetType), I(SetPriority), I(PreLoad), I(Lock), I(Unlock), I(GetDesc), {0}};

static const method_t shader_methods[] = {COUNTED(IDirect3DPixelShader9), {0}};
static const method_t block_methods[] = {COUNTED(IDirect3DStateBlock9), SLOT(IDirect3DStateBlock9, block, Capture), SLOT(IDirect3DStateBlock9, block, Apply), {0}};

FUNCTION(Direct3DCreate9, 1)
{
    RETURN(guest_object(GUEST_DIRECT3D, direct3d_create(A32(0))));
}

static uint32_t tables[GUEST_KINDS];

void objects_add(guest_kind_t kind, const char *name, const method_t *methods)
{
    uint32_t *slots = guest_memory(SLOTS * sizeof *slots);
    for (int i = 0; i < SLOTS; i++) {
        char *text = NULL;
        for (const method_t *method = methods; method->function; method++) {
            if (method->slot != i)
                continue;
            SDL_asprintf(&text, "%s::%s", name, method->name);
            win32hle_register((const win32hle_shim[]){{text, method->function}, {0}});
            slots[i] = hle_resolve(text);
        }
        if (text)
            continue;
        SDL_asprintf(&text, "%s, method %d", name, i);
        slots[i] = hle_resolve_or_stub(text);
    }
    tables[kind] = guest_address(slots);
}

uint32_t objects_table(guest_kind_t kind)
{
    if (!tables[kind])
        hle_fatal("objects of kind %d are not known", (int)kind);
    return tables[kind];
}

void objects_register(void)
{
    static const win32hle_shim functions[] = {ENTRY(Direct3DCreate9), {0}};
    win32hle_register(functions);
    objects_add(GUEST_DIRECT3D, "IDirect3D9", direct3d_methods);
    objects_add(GUEST_DEVICE, "IDirect3DDevice9", device_methods);
    objects_add(GUEST_TEXTURE, "IDirect3DTexture9", texture_methods);
    objects_add(GUEST_SURFACE, "IDirect3DSurface9", surface_methods);
    objects_add(GUEST_VERTICES, "IDirect3DVertexBuffer9", vertices_methods);
    objects_add(GUEST_INDICES, "IDirect3DIndexBuffer9", indices_methods);
    objects_add(GUEST_SHADER, "IDirect3DPixelShader9", shader_methods);
    objects_add(GUEST_BLOCK, "IDirect3DStateBlock9", block_methods);
    sound_objects_register();
    input_objects_register();
    pictures_register();
}
