#include "guest.h"

#include <SDL3/SDL.h>
#include <string.h>

#include "objects.h"
#include "win32hle.h"

#define KEPT 4096
#define PROXIES 65536
#define CHUNK 256

typedef struct {
    uint32_t table, kind;
    uint64_t object;
} proxy_t;

typedef struct {
    void *object;
    uint32_t address;
} known_t;

static struct {
    uint32_t mark, address, size;
} kept[KEPT];
static known_t known[PROXIES];
static uint32_t spare[CHUNK * 64];
static int spare_count;
static SDL_SpinLock lock;

uint32_t guest_address(const void *pointer)
{
    return hle_va(pointer);
}

void *guest_memory(size_t size)
{
    return size <= UINT32_MAX ? hle_heap_alloc((uint32_t)size, 1) : NULL;
}

void guest_memory_free(void *memory)
{
    hle_heap_free(memory);
}

bool guest_readable(uint32_t address, size_t size)
{
    return address && hle_vm_readable(address, (uint32_t)size);
}

uint32_t guest_keep(const void *data, size_t size)
{
    uint32_t mark = 2166136261u;
    for (size_t i = 0; i < size; i++)
        mark = (mark ^ ((const uint8_t *)data)[i]) * 16777619u;
    for (uint32_t i = 0; i < KEPT; i++) {
        uint32_t place = (mark + i) % KEPT;
        if (kept[place].address && (kept[place].mark != mark || kept[place].size != size || memcmp(hle_ptr(kept[place].address), data, size)))
            continue;
        if (!kept[place].address) {
            void *copy = hle_heap_alloc((uint32_t)size, 0);
            if (!copy)
                hle_fatal("no memory of the game for %u bytes", (unsigned)size);
            memcpy(copy, data, size);
            kept[place].mark = mark;
            kept[place].size = (uint32_t)size;
            kept[place].address = hle_va(copy);
        }
        return kept[place].address;
    }
    hle_fatal("too many texts are kept for the game");
    return 0;
}

static uint32_t rounded(size_t size)
{
    return ((uint32_t)size + 15u) & ~15u;
}

uint32_t guest_push(const void *data, size_t size)
{
    g_esp -= rounded(size);
    memcpy(hle_ptr(g_esp), data, size);
    return g_esp;
}

void guest_pop(void *data, size_t size)
{
    if (data)
        memcpy(data, hle_ptr(g_esp), size);
    g_esp += rounded(size);
}

static uint32_t place_of(const void *object)
{
    uint64_t number = (uint64_t)(uintptr_t)object >> 4;
    return (uint32_t)((number * 0x9E3779B97F4A7C15ull) >> 48) % PROXIES;
}

static uint32_t new_proxy(void)
{
    if (!spare_count) {
        uint8_t *chunk = hle_heap_alloc(CHUNK * sizeof(proxy_t), 1);
        if (!chunk)
            hle_fatal("no memory of the game for objects");
        for (spare_count = 0; spare_count < CHUNK; spare_count++)
            spare[spare_count] = hle_va(chunk) + (uint32_t)spare_count * (uint32_t)sizeof(proxy_t);
    }
    return spare[--spare_count];
}

uint32_t guest_object(guest_kind_t kind, void *object)
{
    if (!object)
        return 0;
    uint32_t place = place_of(object);
    SDL_LockSpinlock(&lock);
    while (known[place].object && known[place].object != object)
        place = (place + 1) % PROXIES;
    if (!known[place].object)
        known[place] = (known_t){object, new_proxy()};
    uint32_t address = known[place].address;
    proxy_t *proxy = hle_ptr(address);
    if (proxy->kind != (uint32_t)kind || proxy->object != (uintptr_t)object)
        *proxy = (proxy_t){objects_table(kind), (uint32_t)kind, (uintptr_t)object};
    SDL_UnlockSpinlock(&lock);
    return address;
}

void *guest_object_host(uint32_t address)
{
    return address ? (void *)(uintptr_t)((const proxy_t *)hle_ptr(address))->object : NULL;
}

void guest_object_gone(void *object)
{
    uint32_t place = place_of(object);
    SDL_LockSpinlock(&lock);
    while (known[place].object && known[place].object != object)
        place = (place + 1) % PROXIES;
    if (known[place].object) {
        if (spare_count < (int)SDL_arraysize(spare))
            spare[spare_count++] = known[place].address;
        known[place].object = NULL;
        for (uint32_t next = (place + 1) % PROXIES; known[next].object; next = (next + 1) % PROXIES) {
            known_t moved = known[next];
            known[next].object = NULL;
            uint32_t to = place_of(moved.object);
            while (known[to].object)
                to = (to + 1) % PROXIES;
            known[to] = moved;
        }
    }
    SDL_UnlockSpinlock(&lock);
}

void native32_call_guest(uint32_t address, int count, const uint32_t *arguments)
{
    recomp_func_t function = recomp_lookup(address);
    mach_enter();
    if (!function)
        function = recomp_lookup_import(address);
    if (!function)
        hle_fatal("there is no translated function at %08X", address);
    for (int i = count - 1; i >= 0; i--)
        PUSH32(g_esp, arguments[i]);
    PUSH32(g_esp, RECOMP_RETADDR);
    function();
    mach_leave();
}
