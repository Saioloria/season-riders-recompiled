#define COBJMACROS
#define INITGUID
#include "graphics.h"

#include <stdio.h>
#include <dxgi.h>

#include "crash.h"
#include "log.h"

#define MEGABYTE (1024u * 1024u)
#define INTEL 0x8086
#define ENOUGH 1800
#define LEAST_FOR_TEXTURES 900

static struct {
    unsigned memory, vendor;
    bool known;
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
        char name[128];
        snprintf(name, sizeof name, "%ls", description.Description);
        log_line("graphics card: %s, %u MB", name, card.memory);
        crash_note_card(name, card.memory);
    }
    if (adapter)
        IDXGIAdapter_Release(adapter);
    if (factory)
        IDXGIFactory_Release(factory);
}

int graphics_edges(void)
{
    look();
    return card.known && card.memory >= ENOUGH ? 2 : 1;
}

bool graphics_has_room(void)
{
    look();
    return !card.known || card.memory >= LEAST_FOR_TEXTURES || card.vendor == INTEL;
}
