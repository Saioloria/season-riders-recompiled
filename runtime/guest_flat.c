#include "guest.h"

#include <stdlib.h>
#include <string.h>
#include <windows.h>

uint32_t guest_address(const void *pointer)
{
    return (uint32_t)(uintptr_t)pointer;
}

void *guest_memory(size_t size)
{
    return calloc(1, size);
}

void guest_memory_free(void *memory)
{
    free(memory);
}

bool guest_readable(uint32_t address, size_t size)
{
    return address && !IsBadReadPtr((const void *)(uintptr_t)address, size);
}

uint32_t guest_object(guest_kind_t kind, void *object)
{
    (void)kind;
    return (uint32_t)(uintptr_t)object;
}

void *guest_object_host(uint32_t address)
{
    return (void *)(uintptr_t)address;
}

uint32_t guest_keep(const void *data, size_t size)
{
    (void)size;
    return (uint32_t)(uintptr_t)data;
}

static uint32_t rounded(size_t size)
{
    return ((uint32_t)size + 15u) & ~15u;
}

uint32_t guest_push(const void *data, size_t size)
{
    g_esp -= rounded(size);
    memcpy((void *)(uintptr_t)g_esp, data, size);
    return g_esp;
}

void guest_pop(void *data, size_t size)
{
    if (data)
        memcpy(data, (const void *)(uintptr_t)g_esp, size);
    g_esp += rounded(size);
}
