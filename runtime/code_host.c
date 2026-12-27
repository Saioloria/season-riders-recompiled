#define engine_info engine_info_of_the_code
#include "code.h"
#undef engine_info

#include <math.h>
#include <setjmp.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "hook_list.h"
#include "log.h"

#define VARIABLES(name) \
    recomp_func_t lifted_##name; \
    uint32_t address_##name;
HOOK_LIST(VARIABLES)

#define DECLARED(name) void hook_##name(void);
HOOK_LIST(DECLARED)

int __cdecl _setjmp3(jmp_buf buffer, int count, ...);

engine_info_t engine_info;
const recomp_dispatch_entry_t recomp_dispatch_table[1] = {{0}};
const uint32_t recomp_dispatch_count = 0;
void *code_setjmp, *code_streams;

static const code_t *code;

#define KEPT(name) (void *)(uintptr_t)hook_##name,
void *const code_kept[] = {HOOK_LIST(KEPT)(void *)(uintptr_t)recomp_x87_recentre, (void *)(uintptr_t)recomp_lookup_import, (void *)(uintptr_t)recomp_eh_push,
                           (void *)(uintptr_t)recomp_eh_pop, (void *)(uintptr_t)recomp_lookup_manual, &g_alias_entry, &g_backedges, g_resolve_cache};
double (*code_kept_one[])(double) = {ceil, cos, floor, nearbyint, sin, sqrt, tan, trunc};
double (*const code_kept_two)(double, double) = atan2;
double (*const code_kept_parts)(double, int *) = frexp;
double (*const code_kept_whole)(double, int) = ldexp;
void *(*const code_kept_move)(void *, const void *, size_t) = memmove;
void *(*const code_kept_set)(void *, int, size_t) = memset;
int (*const code_kept_print)(FILE *, const char *, ...) = fprintf;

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

static uint32_t own_stamp(void)
{
    const uint8_t *image = (const uint8_t *)GetModuleHandleA(NULL);
    return ((const IMAGE_NT_HEADERS32 *)(image + ((const IMAGE_DOS_HEADER *)image)->e_lfanew))->FileHeader.TimeDateStamp;
}

bool code_load(const char *path)
{
    code_setjmp = (void *)(uintptr_t)_setjmp3;
    code_streams = (void *)(uintptr_t)__acrt_iob_func;
    HMODULE library = LoadLibraryExA(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    const code_t *(*entry)(void) = library ? (const code_t *(*)(void))(uintptr_t)GetProcAddress(library, CODE_ENTRY) : NULL;
    const code_t *found = entry ? entry() : NULL;
    if (!found) {
        log_line("%s does not load, error %lu", path, GetLastError());
        return false;
    }
    if (found->version != CODE_VERSION || found->info_size != sizeof(engine_info_t) || found->host != own_stamp()) {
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
