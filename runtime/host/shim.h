#ifndef SR_SHIM_H
#define SR_SHIM_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "guest.h"
#include "win32hle.h"

typedef struct {
    const char *name;
    int slot;
    recomp_func_t function;
} method_t;

#define SELF guest_object_host(A32(0))
#define OBJECT(i) guest_object_host(A32(i))
#define FLOAT_AT(i) MEMF(g_esp + 4u + 4u * (i))
#define RETURN(value) \
    do { \
        g_eax = (uint32_t)(value); \
        return; \
    } while (0)

#define METHOD(name, method, count) \
    static void name##_##method##_body(void); \
    static void name##_##method(void) \
    { \
        name##_##method##_body(); \
        g_esp += 4u + 4u * (count); \
    } \
    static void name##_##method##_body(void)

#define FUNCTION(name, count) METHOD(own, name, count)
#define ENTRY(name) {#name, own_##name}

#define SLOT(type, name, method) {#method, offsetof(type##Vtbl, method) / sizeof(void *), name##_##method}
#define COUNTED(type) SLOT(type, object, AddRef), SLOT(type, object, Release)
#define FIRST(type, name) SLOT(type, name, QueryInterface), COUNTED(type)

void objects_add(guest_kind_t kind, const char *name, const method_t *methods);
void sound_objects_register(void);
void input_objects_register(void);
void pictures_register(void);
void window_register(void);

#endif
