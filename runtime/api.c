#define COBJMACROS
#include "api.h"

#include <SDL3/SDL.h>
#include <windows.h>

#include "controls.h"
#include "graphics.h"
#include "log.h"
#include "options.h"
#include "settings.h"

#define LIBRARY "launcher\\dxvk\\d3d9.dll"
#define CACHE "DXVK"
#define STARTING_NOTE "starting.txt"
#define FAILED_NOTE "failed.txt"
#define WORKS_NOTE "works.txt"
#define CANNOT_NOTE "cannot.txt"
#define PROBE "--probe-vulkan"
#define PROBE_TIME 20000
#define PROBE_SIZE 64
#define PROBE_COLOR 0xFF3264C8
#define VERSION "DXVK 3.2.1"
#define PROVEN 60
#define PATH 1100

typedef HRESULT(WINAPI *create_t)(UINT, IDirect3D9Ex **);
typedef HRESULT(WINAPI *create_on_12_t)(UINT, void *, UINT, IDirect3D9Ex **);

static const char *const names[] = {[GRAPHICS_DIRECTX9] = "DirectX 9", [GRAPHICS_DIRECTX12] = "DirectX 12", [GRAPHICS_VULKAN] = "Vulkan"};
static int used = GRAPHICS_DIRECTX9;
static bool unproven;

const char *api_name(void)
{
    return names[used];
}

static bool path_of(char *path, const char *name)
{
    char folder[1024];
    if (!controls_folder(folder, sizeof folder))
        return false;
    SDL_snprintf(path, PATH, "%s\\" CACHE "%s%s", folder, *name ? "\\" : "", name);
    return true;
}

static void remove_note(const char *name)
{
    char path[PATH];
    if (path_of(path, name))
        SDL_RemovePath(path);
}

static void write_note(const char *name)
{
    char path[PATH], text[160];
    int length = SDL_snprintf(text, sizeof text, VERSION ", %s, %s", graphics_name(), graphics_driver());
    if (path_of(path, "") && SDL_CreateDirectory(path) && path_of(path, name))
        SDL_SaveFile(path, text, (size_t)length);
}

static bool has_note(const char *name)
{
    char path[PATH], text[160];
    size_t size;
    char *found = path_of(path, name) ? SDL_LoadFile(path, &size) : NULL;
    SDL_snprintf(text, sizeof text, VERSION ", %s, %s", graphics_name(), graphics_driver());
    bool same = found && !SDL_strcmp(found, text);
    SDL_free(found);
    return same;
}

bool api_vulkan_failed(void)
{
    return has_note(FAILED_NOTE);
}

void api_forget_failure(void)
{
    static const char *const notes[] = {FAILED_NOTE, STARTING_NOTE, CANNOT_NOTE, WORKS_NOTE};
    for (size_t i = 0; i < SDL_arraysize(notes); i++)
        remove_note(notes[i]);
}

static void remember_failure(void)
{
    log_line("Vulkan showed no picture, from now on DirectX 9 is used");
    remove_note(STARTING_NOTE);
    write_note(FAILED_NOTE);
    unproven = false;
}

void api_frame(bool shown)
{
    static int count;
    if (!unproven || !shown || ++count < PROVEN)
        return;
    api_ended();
}

void api_ended(void)
{
    if (unproven)
        remove_note(STARTING_NOTE);
    unproven = false;
}

void api_no_device(void)
{
    if (used == GRAPHICS_VULKAN)
        remember_failure();
}

static int chosen(void)
{
    if (options.original || options.verify || (settings.graphics == GRAPHICS_AUTOMATIC && settings.reshade))
        return GRAPHICS_DIRECTX9;
    return settings.graphics == GRAPHICS_AUTOMATIC ? GRAPHICS_VULKAN : settings.graphics;
}

bool api_is_plain(void)
{
    return chosen() == GRAPHICS_DIRECTX9;
}

static create_t load_library(void)
{
    char cache[PATH];
    wchar_t wide[1024], path[MAX_PATH + 40];
    DWORD length = GetModuleFileNameW(NULL, path, MAX_PATH);
    while (length && path[length - 1] != L'\\')
        length--;
    wcscpy_s(path + length, 40, L"" LIBRARY);
    if (path_of(cache, "") && SDL_CreateDirectory(cache) && MultiByteToWideChar(CP_UTF8, 0, cache, -1, wide, (int)SDL_arraysize(wide)))
        SetEnvironmentVariableW(L"DXVK_SHADER_CACHE_PATH", wide);
    SetEnvironmentVariableW(L"DXVK_LOG_PATH", L"none");
    HMODULE library = LoadLibraryExW(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!library)
        log_line("Vulkan: the library does not load, error %lu", GetLastError());
    return library ? (create_t)(ULONG_PTR)GetProcAddress(library, "Direct3DCreate9Ex") : NULL;
}

static IDirect3D9Ex *create_vulkan(UINT version)
{
    IDirect3D9Ex *created = NULL;
    create_t create = load_library();
    HRESULT result = create ? create(version, &created) : E_NOINTERFACE;
    if (SUCCEEDED(result) && created && created->lpVtbl->GetAdapterCount(created))
        return created;
    log_line("Vulkan: this computer cannot do it, %08lX", result);
    if (created)
        created->lpVtbl->Release(created);
    return NULL;
}

bool api_is_probe(int argc, char **argv)
{
    return argc == 2 && !SDL_strcmp(argv[1], PROBE);
}

static bool draws(IDirect3DDevice9 *device)
{
    IDirect3DSurface9 *target = NULL, *copy = NULL;
    D3DLOCKED_RECT pixels = {0};
    bool ok = SUCCEEDED(IDirect3DDevice9_GetRenderTarget(device, 0, &target)) &&
              SUCCEEDED(IDirect3DDevice9_CreateOffscreenPlainSurface(device, PROBE_SIZE, PROBE_SIZE, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &copy, NULL)) &&
              SUCCEEDED(IDirect3DDevice9_Clear(device, 0, NULL, D3DCLEAR_TARGET, PROBE_COLOR, 1.0f, 0)) &&
              SUCCEEDED(IDirect3DDevice9_GetRenderTargetData(device, target, copy)) && SUCCEEDED(IDirect3DSurface9_LockRect(copy, &pixels, NULL, D3DLOCK_READONLY));
    return ok && pixels.pBits && ((*(const DWORD *)pixels.pBits ^ PROBE_COLOR) & 0xFFFFFF) == 0;
}

int api_probe(void)
{
    IDirect3D9Ex *created = NULL;
    IDirect3DDevice9 *device = NULL;
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    HWND window = CreateWindowW(L"STATIC", L"", WS_POPUP, 0, 0, PROBE_SIZE, PROBE_SIZE, NULL, NULL, GetModuleHandleW(NULL), NULL);
    D3DPRESENT_PARAMETERS parameters = {.BackBufferWidth = PROBE_SIZE, .BackBufferHeight = PROBE_SIZE, .BackBufferFormat = D3DFMT_X8R8G8B8,
                                        .SwapEffect = D3DSWAPEFFECT_DISCARD, .hDeviceWindow = window, .Windowed = TRUE};
    create_t create = load_library();
    bool ok = create && SUCCEEDED(create(D3D_SDK_VERSION, &created)) && IDirect3D9Ex_GetAdapterCount(created) &&
              SUCCEEDED(IDirect3D9Ex_CreateDevice(created, D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window, D3DCREATE_HARDWARE_VERTEXPROCESSING, &parameters, &device)) &&
              draws(device);
    TerminateProcess(GetCurrentProcess(), ok ? 0 : 1);
    return 1;
}

static bool probe(void)
{
    wchar_t program[MAX_PATH], line[MAX_PATH + 40];
    STARTUPINFOW start = {.cb = sizeof start};
    PROCESS_INFORMATION process;
    DWORD code = 1;
    if (!GetModuleFileNameW(NULL, program, MAX_PATH))
        return false;
    swprintf_s(line, SDL_arraysize(line), L"\"%ls\" " L"" PROBE, program);
    if (!CreateProcessW(program, line, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &start, &process))
        return false;
    if (WaitForSingleObject(process.hProcess, PROBE_TIME) != WAIT_OBJECT_0)
        TerminateProcess(process.hProcess, 1);
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    log_line("Vulkan: the test picture ends with %lu", code);
    return code == 0;
}

bool api_can_vulkan(void)
{
    if (has_note(WORKS_NOTE) || has_note(CANNOT_NOTE))
        return has_note(WORKS_NOTE);
    bool works = probe();
    remove_note(works ? CANNOT_NOTE : WORKS_NOTE);
    write_note(works ? WORKS_NOTE : CANNOT_NOTE);
    return works;
}

static IDirect3D9Ex *start_vulkan(UINT version)
{
    if (has_note(STARTING_NOTE))
        remember_failure();
    if (api_vulkan_failed() || !api_can_vulkan())
        return NULL;
    write_note(STARTING_NOTE);
    IDirect3D9Ex *created = create_vulkan(version);
    unproven = created != NULL;
    if (!created)
        remove_note(STARTING_NOTE);
    return created;
}

static IDirect3D9Ex *create_12(UINT version)
{
    struct {
        BOOL on12;
        void *device, *queues[2];
        UINT count, mask;
    } wanted = {.on12 = TRUE};
    IDirect3D9Ex *created = NULL;
    create_on_12_t create = (create_on_12_t)(ULONG_PTR)GetProcAddress(GetModuleHandleW(L"d3d9.dll"), "Direct3DCreate9On12Ex");
    HRESULT result = create ? create(version, &wanted, 1, &created) : E_NOTIMPL;
    if (SUCCEEDED(result) && created)
        return created;
    log_line("DirectX 12: this computer cannot do it, %08lX", result);
    return NULL;
}

IDirect3D9Ex *api_create(UINT version)
{
    int wanted = chosen();
    IDirect3D9Ex *created = wanted == GRAPHICS_VULKAN ? start_vulkan(version) : wanted == GRAPHICS_DIRECTX12 ? create_12(version) : NULL;
    used = created ? wanted : GRAPHICS_DIRECTX9;
    HRESULT result = created ? D3D_OK : Direct3DCreate9Ex(version, &created);
    log_line("graphics: %s, %08lX", api_name(), result);
    return SUCCEEDED(result) ? created : NULL;
}
