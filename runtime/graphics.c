#define COBJMACROS
#define INITGUID
#include "graphics.h"

#include <stdio.h>
#include <dxgi.h>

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
