#define COBJMACROS
#include "direct3d.h"

#include <SDL3/SDL.h>
#include <d3d9.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "api.h"
#include "clip.h"
#include "discord.h"
#include "engine_info.h"
#include "film.h"
#include "graphics.h"
#include "hud.h"
#include "imports.h"
#include "loading.h"
#include "log.h"
#include "measure.h"
#include "native32.h"
#include "notice.h"
#include "options.h"
#include "pace.h"
#include "settings.h"
#include "shadow.h"
#include "packs.h"
#include "pad_state.h"
#include "photo.h"
#include "profile.h"
#include "prompts.h"
#include "quality.h"
#include "trial.h"
#include "render9.h"
#include "rider.h"
#include "reshade.h"
#include "start.h"
#include "trace9.h"
#include "vtable.h"

#define OUTSIDE 500u
#define TEST_FRAME_RATE 60
#define REPORTS 5
#define HOOKS_OF_ORIGINAL 3
#define PRECISION 0x0300
#define NEAREST 0.2f
#define STAGES 8
#define SHARPEST 16
#ifdef SR_PORTABLE
#define OLD_DIRECT3D(version) NULL
#define ONLY_OURS true
#else
#define OLD_DIRECT3D(version) Direct3DCreate9(version)
#define ONLY_OURS false
#endif

static HRESULT(WINAPI *real_create_device)(IDirect3D9 *, UINT, D3DDEVTYPE, HWND, DWORD, D3DPRESENT_PARAMETERS *,
                                           IDirect3DDevice9 **);
static HRESULT(WINAPI *real_present)(IDirect3DDevice9 *, const RECT *, const RECT *, HWND, const RGNDATA *);
static HRESULT(WINAPI *real_create_texture)(IDirect3DDevice9 *, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL,
                                            IDirect3DTexture9 **, HANDLE *);
static HRESULT(WINAPI *real_create_vertices)(IDirect3DDevice9 *, UINT, DWORD, DWORD, D3DPOOL,
                                             IDirect3DVertexBuffer9 **, HANDLE *);
static HRESULT(WINAPI *real_create_indices)(IDirect3DDevice9 *, UINT, DWORD, D3DFORMAT, D3DPOOL,
                                            IDirect3DIndexBuffer9 **, HANDLE *);
static const char *volatile picture_path, *volatile before_path;
static volatile LONG frames;

typedef struct {
    size_t place;
    void *function;
    void **original;
} hook_t;

static HRESULT(WINAPI *real_set_transform)(IDirect3DDevice9 *, D3DTRANSFORMSTATETYPE, const D3DMATRIX *);
static D3DMATRIX view, projection;
static IDirect3DDevice9 *hooked;
static HRESULT(WINAPI *real_begin_block)(IDirect3DDevice9 *);
static HRESULT(WINAPI *real_reset)(IDirect3DDevice9 *, D3DPRESENT_PARAMETERS *);
static HRESULT(WINAPI *real_set_sampler)(IDirect3DDevice9 *, DWORD, D3DSAMPLERSTATETYPE, DWORD);
static HRESULT(WINAPI *real_set_target)(IDirect3DDevice9 *, DWORD, IDirect3DSurface9 *);
static HRESULT(WINAPI *real_set_texture)(IDirect3DDevice9 *, DWORD, IDirect3DBaseTexture9 *);
static HRESULT(WINAPI *real_draw)(IDirect3DDevice9 *, D3DPRIMITIVETYPE, UINT, UINT);
static HRESULT(WINAPI *real_draw_indexed)(IDirect3DDevice9 *, D3DPRIMITIVETYPE, INT, UINT, UINT, UINT, UINT);
static HRESULT(WINAPI *real_draw_data)(IDirect3DDevice9 *, D3DPRIMITIVETYPE, UINT, const void *, UINT);
static IDirect3DSurface9 *own_depth, *kept_depth;
static D3DMULTISAMPLE_TYPE samples;
static DWORD sharpest;
static bool chosen_filter;
static HRESULT(WINAPI *real_end_block)(IDirect3DDevice9 *, IDirect3DStateBlock9 **);
static bool extended;

static void replace(void **slot, void *function, void **original)
{
    if (*slot != function)
        *original = *slot;
    vtable_replace(slot, function);
}

static void average_row(uint8_t *row, const D3DLOCKED_RECT *pixels, LONG width, LONG y, LONG times)
{
    for (LONG x = 0; x < width; x++)
        for (LONG c = 0; c < 4; c++) {
            unsigned sum = 0;
            for (LONG k = 0; k < times * times; k++)
                sum += ((const uint8_t *)pixels->pBits)[(y * times + k / times) * pixels->Pitch + (x * times + k % times) * 4 + c];
            row[x * 4 + c] = (uint8_t)(sum / (unsigned)(times * times));
        }
}

static bool write_bmp(const char *path, const D3DSURFACE_DESC *description, const D3DLOCKED_RECT *pixels)
{
    LONG times = measure_small_width() ? max((LONG)description->Width / measure_small_width(), 1) : 1;
    LONG width = (LONG)description->Width / times, height = (LONG)description->Height / times;
    uint8_t *row = malloc((size_t)width * 4);
    DWORD size = (DWORD)(width * height * 4);
    BITMAPINFOHEADER info = {sizeof info, width, -height, 1, 32, BI_RGB};
    BITMAPFILEHEADER header = {0x4D42, sizeof header + sizeof info + size, 0, 0, sizeof header + sizeof info};
    FILE *file;
    if (!row || fopen_s(&file, path, "wb")) {
        free(row);
        return false;
    }
    fwrite(&header, sizeof header, 1, file);
    fwrite(&info, sizeof info, 1, file);
    for (LONG y = 0; y < height; y++) {
        average_row(row, pixels, width, y, times);
        fwrite(row, 4, (size_t)width, file);
    }
    free(row);
    return !fclose(file);
}

static void save_picture(IDirect3DDevice9 *device, const char *path)
{
    hud_reason("a picture is saved");
    IDirect3DSurface9 *target = NULL, *copy = NULL;
    D3DSURFACE_DESC description = {0};
    D3DLOCKED_RECT pixels = {0};
    HRESULT result = IDirect3DDevice9_GetBackBuffer(device, 0, 0, D3DBACKBUFFER_TYPE_MONO, &target);
    if (SUCCEEDED(result))
        result = IDirect3DSurface9_GetDesc(target, &description);
    const bool smaller = SUCCEEDED(result) && clip_runs() && render9_active() && clip_shrink(&description.Width, &description.Height);
    if (SUCCEEDED(result) && (smaller || description.MultiSampleType != D3DMULTISAMPLE_NONE)) {
        IDirect3DSurface9 *smooth = target;
        target = NULL;
        result = IDirect3DDevice9_CreateRenderTarget(device, description.Width, description.Height, description.Format, D3DMULTISAMPLE_NONE, 0,
                                                     FALSE, &target, NULL);
        if (SUCCEEDED(result))
            result = IDirect3DDevice9_StretchRect(device, smooth, NULL, target, NULL, smaller ? D3DTEXF_LINEAR : D3DTEXF_NONE);
        IDirect3DSurface9_Release(smooth);
    }
    if (SUCCEEDED(result))
        result = IDirect3DDevice9_CreateOffscreenPlainSurface(device, description.Width, description.Height,
                                                              description.Format, D3DPOOL_SYSTEMMEM, &copy, NULL);
    if (SUCCEEDED(result))
        result = IDirect3DDevice9_GetRenderTargetData(device, target, copy);
    if (SUCCEEDED(result))
        result = IDirect3DSurface9_LockRect(copy, &pixels, NULL, D3DLOCK_READONLY);
    if (SUCCEEDED(result)) {
        bool written = !path ? photo_take(pixels.pBits, pixels.Pitch, (int)description.Width, (int)description.Height) : clip_runs() ? clip_add(path, pixels.pBits, pixels.Pitch, (int)description.Width, (int)description.Height) : write_bmp(path, &description, &pixels);
        if (path && (!written || !(film_runs() || clip_runs())))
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
    int calm = pace_calm();
    if (calm && calm < rate)
        rate = calm;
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
        while (!trial_runs() && now.QuadPart - last.QuadPart < frequency.QuadPart / rate) {
            Sleep(1);
            QueryPerformanceCounter(&now);
        }
    }
    last = now;
}

static bool own_pace(void)
{
    return options.seconds && !options.speed && !options.real_pace;
}

static HRESULT WINAPI present(IDirect3DDevice9 *device, const RECT *source, const RECT *target, HWND window,
                              const RGNDATA *region)
{
    const char *path = picture_path;
    HRESULT result = D3D_OK;
    bool changes = render9_active() && rider_changed_place();
    if (!clip_runs() && !photo_hides()) {
        notice_wait();
        prompts_draw(device);
    }
    if (own_pace() && reshade_loaded())
        result = real_present(device, source, target, window, region);
    if (path) {
        if (before_path && render9_active()) {
            render9_without_looks(true);
            save_picture(device, before_path);
            render9_without_looks(false);
        }
        save_picture(device, path);
        picture_path = NULL;
    }
    if (photo_is_due())
        save_picture(device, NULL);
    photo_frame();
    if (film_runs()) {
        save_picture(device, film_picture());
        render9_finish();
        film_next();
    } else if (film_counts()) {
        render9_finish();
        film_next();
    } else if (own_pace()) {
        render9_finish();
        pace_test_run();
    } else {
        if (changes)
            render9_finish();
        else
            result = real_present(device, source, target, window, region);
        if (!trial_runs())
            pace_wait();
        const Uint64 slept = SDL_GetTicksNS();
        if (film_ticks() - pad_state.world_seen > OUTSIDE)
            Sleep(1);
        else
            Sleep(0);
        hud_waited(slept, "the system woke the game late");
    }
    trial_frame();
    if (!film_runs() && !trial_runs())
        quality_watch();
    if (options.measure)
        measure_frame();
    hud_frame();
    if (options.speed && frames % 1024 == 1023)
        hud_report_speed();
    if (InterlockedIncrement(&frames) == 1) {
        log_line("first frame: %08lX", result);
#ifdef _WIN32
        profile_thread = GetCurrentThreadId();
#endif
    }
    api_frame(SUCCEEDED(result));
    start_skip_logos();
    discord_frame();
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
    bool picture = pool == D3DPOOL_MANAGED;
    replace_managed(&usage, &pool);
    HRESULT result = check("texture", real_create_texture(device, width, height, levels, usage, format, pool, texture, shared), pool, usage);
    if (picture && SUCCEEDED(result))
        packs_watch(device, real_create_texture, *texture, width, height, format);
    return result;
}

static HRESULT WINAPI create_vertices(IDirect3DDevice9 *device, UINT length, DWORD usage, DWORD format, D3DPOOL pool,
                                      IDirect3DVertexBuffer9 **buffer, HANDLE *shared)
{
    bool managed = pool == D3DPOOL_MANAGED;
    replace_managed(&usage, &pool);
    HRESULT result = check("vertex buffer", real_create_vertices(device, length, usage, format, pool, buffer, shared),
                           pool, usage);
    if (SUCCEEDED(result) && managed && !render9_active())
        shadow_attach(*buffer, length, (usage & D3DUSAGE_DYNAMIC) != 0);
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

static bool leaves_out(IDirect3DDevice9 *device)
{
    DWORD format = 0;
    return photo_hides() && SUCCEEDED(IDirect3DDevice9_GetFVF(device, &format)) && (format & D3DFVF_POSITION_MASK) == D3DFVF_XYZRHW;
}

static HRESULT WINAPI draw(IDirect3DDevice9 *device, D3DPRIMITIVETYPE kind, UINT first, UINT count)
{
    return leaves_out(device) ? D3D_OK : real_draw(device, kind, first, count);
}

static HRESULT WINAPI draw_indexed(IDirect3DDevice9 *device, D3DPRIMITIVETYPE kind, INT base, UINT lowest, UINT vertices, UINT first, UINT count)
{
    return leaves_out(device) ? D3D_OK : real_draw_indexed(device, kind, base, lowest, vertices, first, count);
}

static HRESULT WINAPI draw_data(IDirect3DDevice9 *device, D3DPRIMITIVETYPE kind, UINT count, const void *data, UINT stride)
{
    return leaves_out(device) ? D3D_OK : real_draw_data(device, kind, count, data, stride);
}

static HRESULT WINAPI set_sampler(IDirect3DDevice9 *device, DWORD stage, D3DSAMPLERSTATETYPE state, DWORD value)
{
    if (state == D3DSAMP_MINFILTER && value == D3DTEXF_LINEAR && sharpest > 1) {
        DWORD wanted = min(sharpest, (DWORD)quality_sharpness());
        chosen_filter = true;
        real_set_sampler(device, stage, D3DSAMP_MAXANISOTROPY, wanted);
        value = wanted > 1 ? D3DTEXF_ANISOTROPIC : D3DTEXF_LINEAR;
    }
    return real_set_sampler(device, stage, state, value);
}

static void forget_depth(void)
{
    if (own_depth)
        IDirect3DSurface9_Release(own_depth);
    if (kept_depth)
        IDirect3DSurface9_Release(kept_depth);
    own_depth = kept_depth = NULL;
}

static void use_own_depth(IDirect3DDevice9 *device, const D3DSURFACE_DESC *target)
{
    D3DSURFACE_DESC description = {0};
    if (own_depth)
        IDirect3DSurface9_GetDesc(own_depth, &description);
    if (own_depth && (description.Width != target->Width || description.Height != target->Height)) {
        IDirect3DSurface9_Release(own_depth);
        own_depth = NULL;
    }
    if (!own_depth)
        check("depth buffer", IDirect3DDevice9_CreateDepthStencilSurface(device, target->Width, target->Height, D3DFMT_D24S8, D3DMULTISAMPLE_NONE,
                                                                         0, TRUE, &own_depth, NULL), D3DPOOL_DEFAULT, 0);
    if (!own_depth)
        return;
    if (!kept_depth)
        IDirect3DDevice9_GetDepthStencilSurface(device, &kept_depth);
    IDirect3DDevice9_SetDepthStencilSurface(device, own_depth);
}

static HRESULT WINAPI set_texture(IDirect3DDevice9 *device, DWORD stage, IDirect3DBaseTexture9 *texture)
{
    IDirect3DBaseTexture9 *shown = packs_instead_of(texture);
    if (shown && render9_wants_kinds())
        render9_made_of(shown, packs_kind(texture));
    return real_set_texture(device, stage, shown);
}

static HRESULT WINAPI set_target(IDirect3DDevice9 *device, DWORD index, IDirect3DSurface9 *surface)
{
    D3DSURFACE_DESC description = {0};
    HRESULT result = real_set_target(device, index, surface);
    if (index || !surface || samples == D3DMULTISAMPLE_NONE || FAILED(result) || FAILED(IDirect3DSurface9_GetDesc(surface, &description)))
        return result;
    if (description.MultiSampleType == D3DMULTISAMPLE_NONE) {
        use_own_depth(device, &description);
    } else if (kept_depth) {
        IDirect3DDevice9_SetDepthStencilSurface(device, kept_depth);
        IDirect3DSurface9_Release(kept_depth);
        kept_depth = NULL;
    }
    return result;
}

static void smooth_edges(IDirect3D9 *direct3d, UINT adapter, D3DDEVTYPE type, D3DPRESENT_PARAMETERS *parameters)
{
    static const D3DMULTISAMPLE_TYPE steps[] = {D3DMULTISAMPLE_NONE, D3DMULTISAMPLE_2_SAMPLES, D3DMULTISAMPLE_4_SAMPLES, D3DMULTISAMPLE_8_SAMPLES};
    int step = options.original ? 0 : quality_edges((int)parameters->BackBufferWidth, (int)parameters->BackBufferHeight);
    while (step > 0 && (FAILED(IDirect3D9_CheckDeviceMultiSampleType(direct3d, adapter, type, D3DFMT_X8R8G8B8, TRUE, steps[step], NULL)) ||
                        FAILED(IDirect3D9_CheckDeviceMultiSampleType(direct3d, adapter, type, D3DFMT_D24S8, TRUE, steps[step], NULL))))
        step--;
    samples = steps[step];
    if (options.original)
        return;
    parameters->MultiSampleType = samples;
    parameters->MultiSampleQuality = 0;
    if (samples != D3DMULTISAMPLE_NONE)
        parameters->Flags &= ~(DWORD)D3DPRESENTFLAG_LOCKABLE_BACKBUFFER;
    log_line("smooth edges: %d samples, flags %08lX", (int)samples, parameters->Flags);
}

static HRESULT show_loading(IDirect3DDevice9 *device, bool halfway)
{
    if (!options.seconds)
        return real_present(device, NULL, NULL, NULL, NULL);
    if (halfway && options.shots[0]) {
        char path[MAX_PATH];
        snprintf(path, sizeof path, "%s" FOLDER_MARK "loading.png", options.shots);
        save_picture(device, path);
    }
    render9_finish();
    return D3D_OK;
}

static HRESULT WINAPI reset(IDirect3DDevice9 *device, D3DPRESENT_PARAMETERS *parameters)
{
    IDirect3D9 *direct3d = NULL;
    forget_depth();
    if (SUCCEEDED(IDirect3DDevice9_GetDirect3D(device, &direct3d))) {
        smooth_edges(direct3d, D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, parameters);
        IDirect3D9_Release(direct3d);
    }
    if (!options.original)
        parameters->PresentationInterval = pace_interval();
    HRESULT result = real_reset(device, parameters);
    for (DWORD stage = 0; chosen_filter && SUCCEEDED(result) && stage < STAGES; stage++) {
        set_sampler(device, stage, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
        set_sampler(device, stage, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
        set_sampler(device, stage, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
    }
    hud_picture(parameters->BackBufferWidth, parameters->BackBufferHeight, (int)samples);
    log_line("Direct3D reset to %ux%u: %08lX", parameters->BackBufferWidth, parameters->BackBufferHeight, result);
    if (SUCCEEDED(result) && render9_active())
        loading_shaders(device, show_loading);
    return result;
}

static HRESULT WINAPI begin_block(IDirect3DDevice9 *device);
static HRESULT WINAPI end_block(IDirect3DDevice9 *device, IDirect3DStateBlock9 **block);

static const hook_t hooks[] = {
    {offsetof(IDirect3DDevice9Vtbl, EndStateBlock), (void *)(ULONG_PTR)end_block, (void **)&real_end_block},
    {offsetof(IDirect3DDevice9Vtbl, BeginStateBlock), (void *)(ULONG_PTR)begin_block, (void **)&real_begin_block},
    {offsetof(IDirect3DDevice9Vtbl, Present), (void *)(ULONG_PTR)present, (void **)&real_present},
    {offsetof(IDirect3DDevice9Vtbl, CreateTexture), (void *)(ULONG_PTR)create_texture, (void **)&real_create_texture},
    {offsetof(IDirect3DDevice9Vtbl, CreateVertexBuffer), (void *)(ULONG_PTR)create_vertices,
     (void **)&real_create_vertices},
    {offsetof(IDirect3DDevice9Vtbl, CreateIndexBuffer), (void *)(ULONG_PTR)create_indices,
     (void **)&real_create_indices},
    {offsetof(IDirect3DDevice9Vtbl, Reset), (void *)(ULONG_PTR)reset, (void **)&real_reset},
    {offsetof(IDirect3DDevice9Vtbl, SetSamplerState), (void *)(ULONG_PTR)set_sampler, (void **)&real_set_sampler},
    {offsetof(IDirect3DDevice9Vtbl, SetTexture), (void *)(ULONG_PTR)set_texture, (void **)&real_set_texture},
    {offsetof(IDirect3DDevice9Vtbl, SetRenderTarget), (void *)(ULONG_PTR)set_target, (void **)&real_set_target},
    {offsetof(IDirect3DDevice9Vtbl, SetTransform), (void *)(ULONG_PTR)set_transform, (void **)&real_set_transform},
    {offsetof(IDirect3DDevice9Vtbl, DrawPrimitive), (void *)(ULONG_PTR)draw, (void **)&real_draw},
    {offsetof(IDirect3DDevice9Vtbl, DrawIndexedPrimitive), (void *)(ULONG_PTR)draw_indexed, (void **)&real_draw_indexed},
    {offsetof(IDirect3DDevice9Vtbl, DrawPrimitiveUP), (void *)(ULONG_PTR)draw_data, (void **)&real_draw_data},
};

static int hook_count(void)
{
    return extended ? ARRAYSIZE(hooks) : HOOKS_OF_ORIGINAL;
}

#ifdef SR_PORTABLE
static void find_library(IDirect3DDevice9 *device)
{
    (void)device;
}
#else
static uint32_t library_start, library_size, own_start, own_size;

int direct3d_is_quick(uint32_t address)
{
    if (address - library_start < library_size || render9_is_quick(address))
        return 1;
    if (address - own_start >= own_size)
        return 0;
    if (imports_are_quick(address))
        return 1;
    for (int i = 0; i < ARRAYSIZE(hooks); i++)
        if (address == (uint32_t)(ULONG_PTR)hooks[i].function)
            return hooks[i].function != (void *)(ULONG_PTR)present && hooks[i].function != (void *)(ULONG_PTR)reset;
    return 0;
}

static uint32_t size_of(HMODULE module)
{
    return ((const IMAGE_NT_HEADERS *)((const char *)module + ((const IMAGE_DOS_HEADER *)module)->e_lfanew))->OptionalHeader.SizeOfImage;
}

void direct3d_find_itself(void)
{
    HMODULE own = GetModuleHandleW(NULL);
    own_start = (uint32_t)(ULONG_PTR)own;
    own_size = size_of(own);
}

static void find_library(IDirect3DDevice9 *device)
{
    HMODULE library = NULL;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            (const wchar_t *)(ULONG_PTR)device->lpVtbl->Clear, &library))
        return;
    library_start = (uint32_t)(ULONG_PTR)library;
    library_size = size_of(library);
}
#endif

static bool install(IDirect3DDevice9 *device, int count)
{
    bool changed = false;
    for (int i = 0; i < count; i++) {
        void **slot = (void **)((char *)device->lpVtbl + hooks[i].place);
        if (*slot == hooks[i].function)
            continue;
        replace(slot, hooks[i].function, hooks[i].original);
        changed = true;
    }
    return changed;
}

static HRESULT WINAPI begin_block(IDirect3DDevice9 *device)
{
    HRESULT result = real_begin_block(device);
    install(device, 1);
    return result;
}

static HRESULT WINAPI end_block(IDirect3DDevice9 *device, IDirect3DStateBlock9 **block)
{
    HRESULT result = real_end_block(device, block);
    install(device, hook_count());
    return result;
}

static void use_single_precision(void)
{
    mach_enter();
    g_fpu_cw &= (uint16_t)~PRECISION;
    mach_leave();
}

static void find_sharpest(IDirect3D9 *direct3d, UINT adapter, D3DDEVTYPE type)
{
    D3DCAPS9 abilities;
    if (!options.original && extended && SUCCEEDED(IDirect3D9_GetDeviceCaps(direct3d, adapter, type, &abilities)))
        sharpest = min(abilities.MaxAnisotropy, SHARPEST);
}

static HRESULT WINAPI create_device(IDirect3D9 *direct3d, UINT adapter, D3DDEVTYPE type, HWND window, DWORD flags,
                                    D3DPRESENT_PARAMETERS *parameters, IDirect3DDevice9 **device)
{
    log_line("Direct3D device: %ux%u, format %u, %s, flags %08lX, interval %08X", parameters->BackBufferWidth,
             parameters->BackBufferHeight, parameters->BackBufferFormat,
             parameters->Windowed ? "window" : "fullscreen", flags, parameters->PresentationInterval);
    if (extended)
        smooth_edges(direct3d, adapter, type, parameters);
    if (!options.original)
        parameters->PresentationInterval = pace_interval();
    HRESULT result = real_create_device(direct3d, adapter, type, window, flags, parameters, device);
    if (FAILED(result) && samples != D3DMULTISAMPLE_NONE) {
        log_line("no smooth edges: %08lX", result);
        samples = parameters->MultiSampleType = D3DMULTISAMPLE_NONE;
        result = real_create_device(direct3d, adapter, type, window, flags, parameters, device);
    }
    hud_picture(parameters->BackBufferWidth, parameters->BackBufferHeight, (int)samples);
    find_sharpest(direct3d, adapter, type);
    log_line("Direct3D device: %08lX", result);
    if (FAILED(result))
        api_no_device();
    if (SUCCEEDED(result)) {
        hooked = *device;
        if (!render9_active())
            find_library(hooked);
        if (options.trace)
            trace9_start(hooked);
        install(hooked, hook_count());
        if (engine_info.image_base && !(flags & D3DCREATE_FPU_PRESERVE))
            use_single_precision();
        if (render9_active())
            loading_shaders(hooked, show_loading);
    }
    return result;
}

static IDirect3D9 *create_extended(UINT version)
{
    IDirect3D9Ex *created = api_create(version);
    extended = created != NULL;
    return (IDirect3D9 *)created;
}

void *WINAPI direct3d_create(UINT version)
{
    IDirect3D9 *direct3d = NULL;
    if (api_is_plain())
        reshade_load();
    if (ONLY_OURS || options.seconds || !options.original)
        direct3d = create_extended(version);
    if (!direct3d && !options.seconds)
        direct3d = OLD_DIRECT3D(version);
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

bool direct3d_request_picture(const char *path, const char *before)
{
    before_path = before;
    picture_path = path;
    if (film_counts())
        film_wait_pictures(1);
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
    if (hooked && install(hooked, hook_count()) && ++times <= REPORTS)
        log_line("Direct3D had taken its functions back after %ld frames", frames);
}
