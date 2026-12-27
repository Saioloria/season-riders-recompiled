#define engine_info engine_info_of_the_code
#include "code.h"
#undef engine_info

#include <SDL3/SDL.h>
#include <math.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#endif

#include "hook_list.h"
#include "log.h"
#include "machine.h"

#define VARIABLES(name) \
    recomp_func_t lifted_##name; \
    uint32_t address_##name;
HOOK_LIST(VARIABLES)

#define DECLARED(name) void hook_##name(void);
HOOK_LIST(DECLARED)

engine_info_t engine_info;
const recomp_dispatch_entry_t recomp_dispatch_table[1] = {{0}};
const uint32_t recomp_dispatch_count = 0;

static const code_t *code;

#ifdef _WIN32
#define PLACE 0x60000000ull
#define ROOM (128u << 20)

void *code_streams, *code_setjmp;
static void *kept_free;

#define ONE(name) \
    double code_##name(double value); \
    double code_##name(double value) \
    { \
        return name(value); \
    }
ONE(ceil)
ONE(cos)
ONE(floor)
ONE(nearbyint)
ONE(sin)
ONE(sqrt)
ONE(tan)
ONE(trunc)

double code_atan2(double y, double x);
double code_frexp(double value, int *power);
double code_ldexp(double value, int power);
void *code_memmove(void *to, const void *from, size_t size);
void *code_memset(void *to, int value, size_t size);
int code_fprintf(FILE *file, const char *format, ...);

double code_atan2(double y, double x)
{
    return atan2(y, x);
}

double code_frexp(double value, int *power)
{
    return frexp(value, power);
}

double code_ldexp(double value, int power)
{
    return ldexp(value, power);
}

void *code_memmove(void *to, const void *from, size_t size)
{
    return memmove(to, from, size);
}

void *code_memset(void *to, int value, size_t size)
{
    return memset(to, value, size);
}

int code_fprintf(FILE *file, const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    int length = vfprintf(file, format, arguments);
    va_end(arguments);
    return length;
}

__attribute__((constructor)) static void keep_free(void)
{
    kept_free = VirtualAlloc((void *)PLACE, ROOM, MEM_RESERVE, PAGE_NOACCESS);
}

static bool is_in_place(const void *library)
{
    return (uintptr_t)library == PLACE;
}

static void prepare(void)
{
    if (kept_free)
        VirtualFree(kept_free, 0, MEM_RELEASE);
    code_streams = (void *)(uintptr_t)__acrt_iob_func;
    code_setjmp = (void *)(uintptr_t)_setjmp;
}
#else
#include <setjmp.h>

#include "bare/jump_size.h"

_Static_assert(sizeof(jmp_buf) == sizeof(bare_jump_t) && _Alignof(jmp_buf) == _Alignof(bare_jump_t), "bare/jump_size.h is wrong");

static bool is_in_place(const void *library)
{
    return library != NULL;
}

static void prepare(void)
{
}
#endif

recomp_func_t code_find(uint32_t address)
{
    uint32_t low = 0, high = code ? code->function_count : 0;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2, found = code->functions[middle].address;
        if (found == address)
            return code->functions[middle].func;
        if (found < address)
            low = middle + 1;
        else
            high = middle;
    }
    return NULL;
}

bool code_load(const char *path)
{
    prepare();
    SDL_SharedObject *library = SDL_LoadObject(path);
    const code_t *(*entry)(void) = library ? (const code_t *(*)(void))SDL_LoadFunction(library, CODE_ENTRY) : NULL;
    const code_t *found = entry ? entry() : NULL;
    if (!found) {
        log_line("%s does not load: %s", path, SDL_GetError());
        return false;
    }
    if (!is_in_place(library)) {
        log_line("%s is not at its place, something else is there", path);
        return false;
    }
    if (found->version != CODE_VERSION || found->info_size != sizeof(engine_info_t) || found->host != machine_stamp()) {
        log_line("%s belongs to another version", path);
        return false;
    }
    int i = 0;
#define TAKE(name) \
    lifted_##name = found->hooks[i].lifted; \
    address_##name = found->hooks[i++].address;
    HOOK_LIST(TAKE)
    if (found->hook_count != (uint32_t)i)
        return false;
    engine_info = *found->info;
    code = found;
    return true;
}
