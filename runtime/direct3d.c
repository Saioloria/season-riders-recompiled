#define COBJMACROS
#include "direct3d.h"

#include <d3d9.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "log.h"
#include "options.h"
#include "shadow.h"
#include "prompts.h"
#include "vtable.h"

#define TEST_FRAME_RATE 60
#define REPORTS 5
#define TABLE_SIZE 4096
#define NEAREST 0.2f

static HRESULT(WINAPI *real_create_device)(IDirect3D9 *, UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS *,
                                           IDirect3DDevice9 **);
static HRESULT(WINAPI *real_present)(IDirect3DDevice9 *, const RECT *, const RECT *, HWND, const RGNDATA *);
static HRESULT(WINAPI *real_create_texture)(IDirect3DDevice9 *, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL,
                                            IDirect3DTexture9 **, HANDLE *);
static HRESULT(WINAPI *real_create_vertices)(IDirect3DDevice9 *, UINT, DWORD, DWORD, D3DPOOL,
                                             IDirect3DVertexBuffer9 **, HANDLE *);
static HRESULT(WINAPI *real_create_indices)(IDirect3DDevice9 *, UINT, DWORD, D3DFORMAT, D3DPOOL,
                                            IDirect3DIndexBuffer9 **, HANDLE *);
static const char *volatile picture_path;
static volatile LONG frames;

typedef struct {
    size_t place;
    void *function;
    void **original;
} hook_t;

static HRESULT(WINAPI *real_set_transform)(IDirect3DDevice9 *, D3DTRANSFORMSTATETYPE, const D3DMATRIX *);
static D3DMATRIX view, projection;
static IDirect3DDevice9 *hooked;
static IDirect3DDevice9Vtbl *table;
static bool extended;

static void replace(void **slot, void *function, void **original)
{
    if (*slot != function)
        *original = *slot;
    vtable_replace(slot, function);
}

static bool write_bmp(const char *path, const D3DSURFACE_DESC *description, const D3DLOCKED_RECT *pixels)
{
    LONG width = (LONG)description->Width, height = (LONG)description->Height;
    DWORD size = (DWORD)(width * height * 4);
    BITMAPINFOHEADER info = {sizeof info, width, -height, 1, 32, BI_RGB};
    BITMAPFILEHEADER header = {0x4D42, sizeof header + sizeof info + size, 0, 0, sizeof header + sizeof info};
    FILE *file;
    if (fopen_s(&file, path, "wb"))
        return false;
    fwrite(&header, sizeof header, 1, file);
    fwrite(&info, sizeof info, 1, file);
    for (LONG y = 0; y < height; y++)
        fwrite((const char *)pixels->pBits + y * pixels->Pitch, 4, (size_t)width, file);
    return !fclose(file);
}

static void save_picture(IDirect3DDevice9 *device, const char *path)
{
    IDirect3DSurface9 *target = NULL, *copy = NULL;
    D3DSURFACE_DESC description = {0};
    D3DLOCKED_RECT pixels = {0};
    HRESULT result = IDirect3DDevice9_GetBackBuffer(device, 0, 0, D3DBACKBUFFER_TYPE_MONO, &target);
    if (SUCCEEDED(result))
        result = IDirect3DSurface9_GetDesc(target, &description);
    if (SUCCEEDED(result))
        result = IDirect3DDevice9_CreateOffscreenPlainSurface(device, description.Width, description.Height,
                                                              description.Format, D3DPOOL_SYSTEMMEM, &copy, NULL);
    if (SUCCEEDED(result))
        result = IDirect3DDevice9_GetRenderTargetData(device, target, copy);
    if (SUCCEEDED(result))
        result = IDirect3DSurface9_LockRect(copy, &pixels, NULL, D3DLOCK_READONLY);
    if (SUCCEEDED(result)) {
        bool written = write_bmp(path, &description, &pixels);
        log_line("picture %s: %s, %ux%u, format %u", path, written ? "ok" : "not written", description.Width,
                 description.Height, description.Format);
        IDirect3DSurface9_UnlockRect(copy);
    } else {
        log_line("no picture: %08lX", result);
    }
    if (copy)
        IDirect3DSurface9_Release(copy);
    if (target)
        IDirect3DSurface9_Release(target);
}

static void pace_test_run(void)
{
    static LARGE_INTEGER frequency, last;
    static LONGLONG work, longest;
    LARGE_INTEGER now;
    LONGLONG rate = options.frame_rate ? options.frame_rate : TEST_FRAME_RATE;
    if (!frequency.QuadPart)
        QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&now);
    if (last.QuadPart) {
        LONGLONG used = now.QuadPart - last.QuadPart;
        work += used;
        if (used > longest)
            longest = used;
        if (frames % 500 == 0) {
            log_line("frame %ld: the game needs %.1f ms for a frame, at most %.1f ms", frames,
                     (double)work * 1000 / (double)frequency.QuadPart / 500,
                     (double)longest * 1000 / (double)frequency.QuadPart);
            work = longest = 0;
        }
        while (now.QuadPart - last.QuadPart < frequency.QuadPart / rate) {
            Sleep(1);
            QueryPerformanceCounter(&now);
        }
    }
    last = now;
}

static HRESULT WINAPI present(IDirect3DDevice9 *device, const RECT *source, const RECT *target, HWND window,
                              const RGNDATA *region)
{
    const char *path = picture_path;
    HRESULT result = D3D_OK;
    prompts_draw(device);
    if (path) {
        save_picture(device, path);
        picture_path = NULL;
    }
    if (options.seconds)
        pace_test_run();
    else
        result = real_present(device, source, target, window, region);
    if (InterlockedIncrement(&frames) == 1)
        log_line("first frame: %08lX", result);
    return result;
}

static void replace_managed(DWORD *usage, D3DPOOL *pool)
{
    if (*pool == D3DPOOL_MANAGED) {
        *pool = D3DPOOL_DEFAULT;
        *usage |= D3DUSAGE_DYNAMIC;
    }
}

static HRESULT check(const char *what, HRESULT result, D3DPOOL pool, DWORD usage)
{
    if (FAILED(result))
        log_line("%s failed: %08lX, pool %d, usage %08lX", what, result, pool, usage);
    return result;
}

static HRESULT WINAPI create_texture(IDirect3DDevice9 *device, UINT width, UINT height, UINT levels, DWORD usage,
                                     D3DFORMAT format, D3DPOOL pool, IDirect3DTexture9 **texture, HANDLE *shared)
{
    replace_managed(&usage, &pool);
    return check("texture", real_create_texture(device, width, height, levels, usage, format, pool, texture, shared),
                 pool, usage);
}

static HRESULT WINAPI create_vertices(IDirect3DDevice9 *device, UINT length, DWORD usage, DWORD format, D3DPOOL pool,
                                      IDirect3DVertexBuffer9 **buffer, HANDLE *shared)
{
    bool managed = pool == D3DPOOL_MANAGED;
    replace_managed(&usage, &pool);
    HRESULT result = check("vertex buffer", real_create_vertices(device, length, usage, format, pool, buffer, shared),
                           pool, usage);
    if (SUCCEEDED(result) && managed)
        shadow_attach(*buffer, length);
    return result;
}

static HRESULT WINAPI create_indices(IDirect3DDevice9 *device, UINT length, DWORD usage, D3DFORMAT format,
                                     D3DPOOL pool, IDirect3DIndexBuffer9 **buffer, HANDLE *shared)
{
    replace_managed(&usage, &pool);
    return check("index buffer", real_create_indices(device, length, usage, format, pool, buffer, shared), pool,
                 usage);
}

static HRESULT WINAPI set_transform(IDirect3DDevice9 *device, D3DTRANSFORMSTATETYPE state, const D3DMATRIX *matrix)
{
    static D3DMATRIX last_view;
    if (state == D3DTS_VIEW)
        last_view = *matrix;
    if (state == D3DTS_PROJECTION && matrix->_34 != 0.0f) {
        view = last_view;
        projection = *matrix;
    }
    return real_set_transform(device, state, matrix);
}

static const hook_t *device_hooks(int *count)
{
    static const hook_t hooks[] = {
        {offsetof(IDirect3DDevice9Vtbl, Present), (void *)(ULONG_PTR)present, (void **)&real_present},
        {offsetof(IDirect3DDevice9Vtbl, CreateTexture), (void *)(ULONG_PTR)create_texture,
         (void **)&real_create_texture},
        {offsetof(IDirect3DDevice9Vtbl, CreateVertexBuffer), (void *)(ULONG_PTR)create_vertices,
         (void **)&real_create_vertices},
        {offsetof(IDirect3DDevice9Vtbl, CreateIndexBuffer), (void *)(ULONG_PTR)create_indices,
         (void **)&real_create_indices},
        {offsetof(IDirect3DDevice9Vtbl, SetTransform), (void *)(ULONG_PTR)set_transform, (void **)&real_set_transform},
    };
    *count = extended ? ARRAYSIZE(hooks) : 1;
    return hooks;
}

static bool copy_table(const IDirect3DDevice9 *device)
{
    MEMORY_BASIC_INFORMATION memory;
    const char *start = (const char *)device->lpVtbl;
    if (!VirtualQuery(start, &memory, sizeof memory))
        return false;
    size_t readable = (size_t)((const char *)memory.BaseAddress + memory.RegionSize - start);
    if (readable < sizeof *table)
        return false;
    table = malloc(TABLE_SIZE);
    if (!table)
        return false;
    memset(table, 0, TABLE_SIZE);
    memcpy(table, start, min(readable, TABLE_SIZE));
    return true;
}

static void hook_device(IDirect3DDevice9 *device)
{
    int count;
    const hook_t *hooks = device_hooks(&count);
    if (!copy_table(device)) {
        log_line("the functions of Direct3D cannot be replaced");
        return;
    }
    for (int i = 0; i < count; i++) {
        void **slot = (void **)((char *)table + hooks[i].place);
        *hooks[i].original = *slot;
        *slot = hooks[i].function;
    }
    device->lpVtbl = table;
    hooked = device;
}

static HRESULT WINAPI create_device(IDirect3D9 *direct3d, UINT adapter, D3DDEVTYPE type, HWND window, DWORD flags,
                                    D3DPRESENT_PARAMETERS *parameters, IDirect3DDevice9 **device)
{
    log_line("Direct3D device: %ux%u, format %u, %s, flags %08lX, interval %08X", parameters->BackBufferWidth,
             parameters->BackBufferHeight, parameters->BackBufferFormat,
             parameters->Windowed ? "window" : "fullscreen", flags, parameters->PresentationInterval);
    HRESULT result = real_create_device(direct3d, adapter, type, window, flags, parameters, device);
    log_line("Direct3D device: %08lX", result);
    if (SUCCEEDED(result))
        hook_device(*device);
    return result;
}

static IDirect3D9 *create_extended(UINT version)
{
    IDirect3D9Ex *created = NULL;
    HRESULT result = Direct3DCreate9Ex(version, &created);
    if (FAILED(result))
        log_line("Direct3DCreate9Ex: %08lX", result);
    extended = SUCCEEDED(result);
    return (IDirect3D9 *)created;
}

void *WINAPI direct3d_create(UINT version)
{
    IDirect3D9 *direct3d = NULL;
    if (options.seconds || !options.original)
        direct3d = create_extended(version);
    if (!direct3d && !options.seconds)
        direct3d = Direct3DCreate9(version);
    if (direct3d)
        replace((void **)&direct3d->lpVtbl->CreateDevice, (void *)(ULONG_PTR)create_device,
                (void **)&real_create_device);
    return direct3d;
}

bool direct3d_project(const float *place, float *x, float *y)
{
    float in_view[3];
    for (int i = 0; i < 3; i++)
        in_view[i] = place[0] * view.m[0][i] + place[1] * view.m[1][i] + place[2] * view.m[2][i] + view.m[3][i];
    float depth = in_view[2] * projection._34;
    if (depth < NEAREST)
        return false;
    *x = (1.0f + in_view[0] * projection._11 / depth) / 2.0f;
    *y = (1.0f - in_view[1] * projection._22 / depth) / 2.0f;
    return true;
}

void direct3d_camera_axes(float *right, float *up)
{
    for (int i = 0; i < 3; i++) {
        right[i] = view.m[i][0];
        up[i] = view.m[i][1];
    }
}

bool direct3d_can_resize(void)
{
    return extended;
}

bool direct3d_request_picture(const char *path)
{
    picture_path = path;
    for (int i = 0; i < 40 && picture_path; i++)
        Sleep(50);
    if (picture_path)
        log_line("no picture: the game shows no frames");
    return !picture_path;
}

unsigned direct3d_frames(void)
{
    return (unsigned)frames;
}

void direct3d_keep_hooks(void)
{
    static unsigned times;
    if (!hooked || hooked->lpVtbl == table)
        return;
    hooked->lpVtbl = table;
    if (++times <= REPORTS)
        log_line("Direct3D had taken its functions back after %ld frames", frames);
}
