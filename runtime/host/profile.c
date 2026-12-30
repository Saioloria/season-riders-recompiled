#include "profile.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "log.h"
#include "options.h"

#ifdef _WIN32
#include <psapi.h>
#endif

#define PLACES 40000

#if defined(_WIN32) && defined(_M_X64)

#define DEEPEST 40

static uint64_t places[PLACES], callers[PLACES];
static uint64_t program_start, program_end;
static unsigned place_count;
static volatile LONG running;
static HANDLE target;

static uint64_t caller_of(CONTEXT context)
{
    for (int i = 0; i < DEEPEST && context.Rip; i++) {
        DWORD64 base = 0, frame = 0;
        void *handler = NULL;
        if (context.Rip >= program_start && context.Rip < program_end)
            return context.Rip;
        PRUNTIME_FUNCTION function = RtlLookupFunctionEntry(context.Rip, &base, NULL);
        if (function) {
            RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, context.Rip, function, &context, &handler, &frame, NULL);
        } else {
            context.Rip = *(const DWORD64 *)context.Rsp;
            context.Rsp += 8;
        }
    }
    return 0;
}

static DWORD WINAPI sample(LPVOID unused)
{
    (void)unused;
    while (running && place_count < PLACES) {
        CONTEXT context = {.ContextFlags = CONTEXT_FULL};
        Sleep(1);
        if (SuspendThread(target) == (DWORD)-1)
            break;
        bool ok = GetThreadContext(target, &context);
        if (ok)
            callers[place_count] = caller_of(context);
        ResumeThread(target);
        if (ok)
            places[place_count++] = context.Rip;
    }
    return 0;
}

static HANDLE game_thread(void)
{
    return OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, profile_thread);
}

void profile_start(HANDLE thread)
{
    (void)thread;
    MODULEINFO program = {0};
    GetModuleInformation(GetCurrentProcess(), GetModuleHandleA(NULL), &program, sizeof program);
    program_start = (uint64_t)(uintptr_t)program.lpBaseOfDll;
    program_end = program_start + program.SizeOfImage;
    target = game_thread();
    place_count = 0;
    running = target != NULL;
    if (running)
        CloseHandle(CreateThread(NULL, 0, sample, NULL, 0, NULL));
    else
        log_line("profile: the thread of the game was not found");
}

void profile_report(void)
{
    char path[OPTION_PATH + 8], name[MAX_PATH];
    if (!InterlockedExchange(&running, 0))
        return;
    Sleep(20);
    snprintf(path, sizeof path, "%s.places", options.log);
    FILE *file = fopen(path, "w");
    for (unsigned i = 0; file && i < place_count; i++) {
        HMODULE module = NULL;
        strcpy(name, "?");
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)(uintptr_t)places[i], &module))
            GetModuleFileNameA(module, name, sizeof name);
        fprintf(file, "%s\t%llx\t%llx\n", name, (unsigned long long)(places[i] - (uintptr_t)module), (unsigned long long)(callers[i] ? callers[i] - program_start : 0));
    }
    if (file)
        fclose(file);
    CloseHandle(target);
    log_line("profile: %u samples in %s, tools/places.py names them", place_count, path);
}

#else

void profile_start(HANDLE thread)
{
    (void)thread;
}

void profile_report(void)
{
}

#endif

unsigned long profile_thread;
