#include "profile.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "log.h"
#include "native32.h"

#define SLOTS 4096
#define MODULES 64

typedef struct {
    uint32_t function;
    unsigned count;
} sample_t;

typedef struct {
    char name[MAX_PATH];
    unsigned count;
} module_t;

static HANDLE target;
static sample_t functions[SLOTS];
static module_t modules[MODULES];
static unsigned total;
static volatile LONG running;

static void count_function(uint32_t function)
{
    for (unsigned i = 0, slot = function / 16; i < SLOTS; i++, slot++) {
        sample_t *entry = &functions[slot % SLOTS];
        if (entry->function && entry->function != function)
            continue;
        entry->function = function;
        entry->count++;
        return;
    }
}

static void count_module(DWORD address)
{
    char name[MAX_PATH] = "?";
    HMODULE module = NULL;
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCSTR)(ULONG_PTR)address, &module))
        GetModuleFileNameA(module, name, sizeof name);
    const char *file = strrchr(name, '\\') ? strrchr(name, '\\') + 1 : name;
    for (int i = 0; i < MODULES; i++) {
        if (modules[i].name[0] && strcmp(modules[i].name, file))
            continue;
        strcpy_s(modules[i].name, sizeof modules[i].name, file);
        modules[i].count++;
        return;
    }
}

static DWORD WINAPI sample(LPVOID unused)
{
    (void)unused;
    while (running) {
        CONTEXT context = {0};
        context.ContextFlags = CONTEXT_CONTROL;
        Sleep(2);
        if (SuspendThread(target) == (DWORD)-1)
            break;
        BOOL ok = GetThreadContext(target, &context);
        uint32_t function = g_cur_func;
        ResumeThread(target);
        if (!ok)
            continue;
        count_function(function);
        count_module(context.Eip);
        total++;
    }
    return 0;
}

static int by_samples(const void *a, const void *b)
{
    unsigned left = ((const sample_t *)a)->count, right = ((const sample_t *)b)->count;
    return (left < right) - (left > right);
}

static int by_module_samples(const void *a, const void *b)
{
    unsigned left = ((const module_t *)a)->count, right = ((const module_t *)b)->count;
    return (left < right) - (left > right);
}

void profile_start(HANDLE thread)
{
    target = thread;
    total = 0;
    memset(functions, 0, sizeof functions);
    memset(modules, 0, sizeof modules);
    running = 1;
    CloseHandle(CreateThread(NULL, 0, sample, NULL, 0, NULL));
}

void profile_report(void)
{
    if (!InterlockedExchange(&running, 0))
        return;
    Sleep(20);
    qsort(functions, SLOTS, sizeof functions[0], by_samples);
    qsort(modules, MODULES, sizeof modules[0], by_module_samples);
    log_line("profile: %u samples", total);
    for (int i = 0; i < 8 && modules[i].count; i++)
        log_line("  %5.1f %% in %s", 100.0 * modules[i].count / total, modules[i].name);
    for (int i = 0; i < 15 && functions[i].count; i++)
        log_line("  %5.1f %% in or below sub_%08X", 100.0 * functions[i].count / total, functions[i].function);
}
