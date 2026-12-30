#include "profile.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <dbghelp.h>

#include "log.h"
#include "native32.h"
#include "options.h"
#include "recomp_trace.h"

#define SLOTS 4096
#define MODULES 64
#define PLACES 20000
#define NAMES 600
#define SHOWN_PLACES 14

typedef struct {
    uint32_t function;
    unsigned count;
} sample_t;

typedef struct {
    char name[MAX_PATH];
    unsigned count;
} module_t;

unsigned long profile_thread;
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

static DWORD places[PLACES];
static const char *calls[PLACES];
static unsigned place_count;

static void name_place(DWORD address, char *text, size_t size)
{
    union {
        SYMBOL_INFO info;
        char room[sizeof(SYMBOL_INFO) + 200];
    } symbol = {.info = {.SizeOfStruct = sizeof(SYMBOL_INFO), .MaxNameLen = 200}};
    IMAGEHLP_MODULE module = {.SizeOfStruct = sizeof module};
    DWORD64 offset;
    bool named = SymFromAddr(GetCurrentProcess(), address, &offset, &symbol.info);
    SymGetModuleInfo(GetCurrentProcess(), address, &module);
    snprintf(text, size, "%s!%s", module.ModuleName, named ? symbol.info.Name : "?");
}

static void write_places(void)
{
    char path[MAX_PATH + 8];
    snprintf(path, sizeof path, "%s.places", options.log);
    FILE *file = fopen(path, "w");
    for (unsigned i = 0; file && i < place_count; i++)
        fprintf(file, "%08lX %s\n", places[i], calls[i] ? calls[i] : "");
    if (file)
        fclose(file);
}

static void report_places(void)
{
    static struct {
        char name[120];
        unsigned count;
    } names[NAMES];
    memset(names, 0, sizeof names);
    SymInitialize(GetCurrentProcess(), NULL, TRUE);
    for (unsigned i = 0; i < place_count; i++) {
        char text[120];
        int k = 0;
        name_place(places[i], text, sizeof text);
        while (k < NAMES - 1 && names[k].count && strcmp(names[k].name, text))
            k++;
        strcpy_s(names[k].name, sizeof names[k].name, text);
        names[k].count++;
    }
    for (int row = 0; row < SHOWN_PLACES; row++) {
        int most = 0;
        for (int k = 1; k < NAMES; k++)
            if (names[k].count > names[most].count)
                most = k;
        if (names[most].count)
            log_line("  %5.1f %% at %s", 100.0 * names[most].count / place_count, names[most].name);
        names[most].count = 0;
    }
    SymCleanup(GetCurrentProcess());
    place_count = 0;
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
        const char *call = g_cur_import;
        ResumeThread(target);
        if (!ok)
            continue;
        count_function(function);
        count_module(context.Eip);
        if (place_count < PLACES)
            calls[place_count] = call, places[place_count++] = context.Eip;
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
    total = place_count = 0;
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
    write_places();
    report_places();
}
