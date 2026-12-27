#ifndef SR_GUEST_H
#define SR_GUEST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "recomp_types.h"

typedef enum {
    GUEST_DIRECT3D,
    GUEST_DEVICE,
    GUEST_TEXTURE,
    GUEST_SURFACE,
    GUEST_VERTICES,
    GUEST_INDICES,
    GUEST_SHADER,
    GUEST_BLOCK,
    GUEST_TARGET,
    GUEST_SOUND,
    GUEST_SOUND_BUFFER,
    GUEST_SOUND_SPACE,
    GUEST_SOUND_LISTENER,
    GUEST_INPUT,
    GUEST_INPUT_DEVICE,
    GUEST_BYTES,
    GUEST_KINDS
} guest_kind_t;

static inline void *guest_pointer(uint32_t address)
{
    return address ? (void *)ADDR(address) : NULL;
}

uint32_t guest_address(const void *pointer);
void *guest_memory(size_t size);
void guest_memory_free(void *memory);
bool guest_readable(uint32_t address, size_t size);
uint32_t guest_object(guest_kind_t kind, void *object);
void *guest_object_host(uint32_t address);
uint32_t guest_keep(const void *data, size_t size);
uint32_t guest_push(const void *data, size_t size);
void guest_pop(void *data, size_t size);

#endif
