#include "api.h"

#include <SDL3/SDL.h>

#include "controls.h"
#include "graphics.h"
#include "log.h"
#include "options.h"
#include "render9.h"
#include "reshade.h"
#include "settings.h"

#define FOLDER "graphics"
#define BEGINNING "starting"
#define FAILURE "failed"
#define PROVEN 60
#define PATH 1100

static const struct {
    const char *name, *driver;
    SDL_GPUShaderFormat shaders;
} ways[SETTING_GRAPHICS] = {
    [GRAPHICS_DIRECTX9] = {"DirectX 9", NULL, 0},
#ifdef _WIN32
    [GRAPHICS_DIRECTX12] = {"DirectX 12", "direct3d12", SDL_GPU_SHADERFORMAT_DXBC},
#endif
#ifdef __APPLE__
    [GRAPHICS_VULKAN] = {"Metal", "metal", SDL_GPU_SHADERFORMAT_MSL},
#else
    [GRAPHICS_VULKAN] = {"Vulkan", "vulkan", SDL_GPU_SHADERFORMAT_SPIRV},
#endif
};
static int used = GRAPHICS_DIRECTX9;
static bool unproven;

const char *api_name(void)
{
    return ways[used].name;
}

static bool path_of(char *path, int graphics, const char *note)
{
    char folder[1024];
    if (!controls_folder(folder, sizeof folder))
        return false;
    if (note)
        SDL_snprintf(path, PATH, "%s/" FOLDER "/%s-%s.txt", folder, ways[graphics].driver, note);
    else
        SDL_snprintf(path, PATH, "%s/" FOLDER, folder);
    return true;
}

static void remove_note(int graphics, const char *note)
{
    char path[PATH];
    if (path_of(path, graphics, note))
        SDL_RemovePath(path);
}

static int describe(char *text, size_t size)
{
    return SDL_snprintf(text, size, SR_VERSION ", %s, %s", graphics_name(), graphics_driver());
}

static void write_note(int graphics, const char *note)
{
    char path[PATH], text[200];
    int length = describe(text, sizeof text);
    if (path_of(path, graphics, NULL) && SDL_CreateDirectory(path) && path_of(path, graphics, note))
        SDL_SaveFile(path, text, (size_t)length);
}

static bool has_note(int graphics, const char *note)
{
    char path[PATH], text[200];
    describe(text, sizeof text);
    char *found = path_of(path, graphics, note) ? SDL_LoadFile(path, NULL) : NULL;
    bool same = found && !SDL_strcmp(found, text);
    SDL_free(found);
    return same;
}

bool api_failed(int graphics)
{
    return ways[graphics].driver && has_note(graphics, FAILURE);
}

void api_forget_failure(void)
{
    for (int i = 0; i < SETTING_GRAPHICS; i++) {
        if (!ways[i].driver)
            continue;
        remove_note(i, BEGINNING);
        remove_note(i, FAILURE);
    }
}

static void remember_failure(int graphics)
{
    log_line("%s showed no picture, from now on another way is used", ways[graphics].name);
    remove_note(graphics, BEGINNING);
    write_note(graphics, FAILURE);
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
        remove_note(used, BEGINNING);
    unproven = false;
}

void api_give_up(void)
{
    for (int i = 0; i < SETTING_GRAPHICS; i++)
        if (ways[i].driver)
            remember_failure(i);
}

void api_no_device(void)
{
    if (ways[used].driver)
        remember_failure(used);
}

bool api_is_plain(void)
{
#ifdef SR_PORTABLE
    return false;
#endif
    return options.original || options.verify || settings.graphics == GRAPHICS_DIRECTX9 || (settings.graphics == GRAPHICS_AUTOMATIC && settings.reshade);
}

bool api_works(int graphics)
{
    return ways[graphics].driver && SDL_GPUSupportsShaderFormats(ways[graphics].shaders, ways[graphics].driver);
}

static IDirect3D9Ex *start(int graphics, bool anyway)
{
    if (!ways[graphics].driver)
        return NULL;
    if (has_note(graphics, BEGINNING))
        remember_failure(graphics);
    if (has_note(graphics, FAILURE) && !anyway)
        return NULL;
    write_note(graphics, BEGINNING);
    IDirect3D9Ex *created = render9_create(ways[graphics].driver);
    if (!created) {
        remove_note(graphics, BEGINNING);
        return NULL;
    }
    unproven = true;
    used = graphics;
    return created;
}

static bool wants_reshade(void)
{
#ifdef SR_PORTABLE
    return reshade_load();
#else
    return false;
#endif
}

IDirect3D9Ex *api_create(UINT version)
{
    IDirect3D9Ex *created = NULL;
    if (!api_is_plain()) {
        int first = settings.graphics == GRAPHICS_DIRECTX12 || wants_reshade() ? GRAPHICS_DIRECTX12 : GRAPHICS_VULKAN, second = first == GRAPHICS_VULKAN ? GRAPHICS_DIRECTX12 : GRAPHICS_VULKAN;
        created = start(first, false);
        if (!created)
            created = start(second, false);
#ifdef SR_PORTABLE
        for (int i = 0; !created && i < 2; i++)
            created = start(i ? second : first, true);
#endif
    }
#ifdef SR_PORTABLE
    (void)version;
    HRESULT result = created ? D3D_OK : D3DERR_NOTAVAILABLE;
#else
    HRESULT result = created ? D3D_OK : Direct3DCreate9Ex(version, &created);
#endif
    log_line("graphics: %s, %08lX", api_name(), result);
    return SUCCEEDED(result) ? created : NULL;
}
