#define COBJMACROS
#define INITGUID
#include "graphics.h"

#include <stdio.h>
#ifdef _WIN32
#include <windows.h>
#include <dxgi.h>
#else
#include "render9_inner.h"
#endif

#include "crash.h"
#include "log.h"

#define MEGABYTE (1024u * 1024u)
#define INTEL 0x8086
#define LEAST_FOR_TEXTURES 900

static struct {
    unsigned memory, vendor;
    bool known;
    char name[128], driver[40];
} card;

#ifdef _WIN32
static void look(void)
{
    static bool looked;
    IDXGIFactory *factory = NULL;
    IDXGIAdapter *adapter = NULL;
    DXGI_ADAPTER_DESC description;
    if (looked)
        return;
    looked = true;
    if (SUCCEEDED(CreateDXGIFactory(&IID_IDXGIFactory, (void **)&factory)) && SUCCEEDED(IDXGIFactory_EnumAdapters(factory, 0, &adapter)) &&
        SUCCEEDED(IDXGIAdapter_GetDesc(adapter, &description))) {
        card.memory = (unsigned)(description.DedicatedVideoMemory / MEGABYTE);
        card.vendor = description.VendorId;
        card.known = true;
        LARGE_INTEGER version = {0};
        IDXGIAdapter_CheckInterfaceSupport(adapter, &IID_IDXGIDevice, &version);
        snprintf(card.driver, sizeof card.driver, "%u.%u.%u.%u", HIWORD(version.HighPart), LOWORD(version.HighPart), HIWORD(version.LowPart), LOWORD(version.LowPart));
        snprintf(card.name, sizeof card.name, "%ls", description.Description);
        log_line("graphics card: %s, %u MB", card.name, card.memory);
        crash_note_card(card.name, card.memory);
    }
    if (adapter)
        IDXGIAdapter_Release(adapter);
    if (factory)
        IDXGIFactory_Release(factory);
}
#else
static void look(void)
{
    static bool looked;
    SDL_PropertiesID properties = render9_gpu ? SDL_GetGPUDeviceProperties(render9_gpu) : 0;
    if (looked || !properties)
        return;
    looked = true;
    SDL_strlcpy(card.name, SDL_GetStringProperty(properties, SDL_PROP_GPU_DEVICE_NAME_STRING, ""), sizeof card.name);
    SDL_strlcpy(card.driver, SDL_GetStringProperty(properties, SDL_PROP_GPU_DEVICE_DRIVER_VERSION_STRING, ""), sizeof card.driver);
    log_line("graphics card: %s, driver %s", card.name, card.driver);
    crash_note_card(card.name, 0);
}
#endif

const char *graphics_name(void)
{
    look();
    return card.name;
}

const char *graphics_driver(void)
{
    look();
    return card.driver;
}

unsigned graphics_memory(void)
{
    look();
    return card.memory;
}

bool graphics_has_room(void)
{
    look();
    return !card.known || card.memory >= LEAST_FOR_TEXTURES || card.vendor == INTEL;
}
