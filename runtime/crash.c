#include "crash.h"

#include <SDL3/SDL.h>
#include <ctype.h>
#ifdef _WIN32
#include <intrin.h>
#else
#include <execinfo.h>
#endif
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "crash_report.h"
#include "engine_info.h"
#include "log.h"
#include "mods.h"
#include "options.h"
#include "recomp_types.h"
#include "settings.h"
#include "system.h"

#define KEPT 6
#define CALLS 40
#define SMALLEST_STACK 32
#define SPARE_STACK (128u << 10)

static char card[160];

void crash_note_card(const char *name, unsigned megabytes)
{
    snprintf(card, sizeof card, "%s, %u MB", name, megabytes);
}

static void remove_oldest(const char *folder)
{
    char path[MAX_PATH];
    int count = 0, oldest = 0;
    char **found = SDL_GlobDirectory(folder, "crash *.txt", 0, &count);
    for (int i = 1; i < count; i++)
        if (strcmp(found[i], found[oldest]) < 0)
            oldest = i;
    if (count >= KEPT && snprintf(path, sizeof path, "%s" FOLDER_MARK "%s", folder, found[oldest]) < (int)sizeof path)
        SDL_RemovePath(path);
    SDL_free(found);
}

static FILE *open_report(void)
{
    char folder[MAX_PATH], path[MAX_PATH + 40];
    SDL_Time ticks;
    SDL_DateTime now = {0};
    FILE *file = NULL;
    snprintf(folder, sizeof folder, "%s", options.log[0] ? options.log : "." FOLDER_MARK "x");
    char *end = strrchr(folder, FOLDER_MARK[0]);
    if (!end || end - folder + sizeof CRASH_FOLDER + 1 >= sizeof folder)
        return NULL;
    strcpy_s(end + 1, sizeof folder - (size_t)(end + 1 - folder), CRASH_FOLDER);
    SDL_CreateDirectory(folder);
    remove_oldest(folder);
    SDL_GetCurrentTime(&ticks);
    SDL_TimeToDateTime(ticks, &now, true);
    snprintf(path, sizeof path, "%s" FOLDER_MARK "crash %04d-%02d-%02d %02d.%02d.%02d.txt", folder, now.year, now.month, now.day, now.hour, now.minute, now.second);
    return fopen_s(&file, path, "w") ? NULL : file;
}

#ifdef _WIN32
static const char *name_of(DWORD code)
{
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION: return "access violation";
    case EXCEPTION_STACK_OVERFLOW: return "stack overflow";
    case EXCEPTION_INT_DIVIDE_BY_ZERO: return "division by zero";
    case EXCEPTION_ILLEGAL_INSTRUCTION: return "illegal instruction";
    case EXCEPTION_PRIV_INSTRUCTION: return "privileged instruction";
    default: return "exception";
    }
}

static void write_place(FILE *file, DWORD_PTR address)
{
    char path[MAX_PATH] = "";
    HMODULE module = NULL;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)address, &module);
    if (module)
        GetModuleFileNameA(module, path, MAX_PATH);
    const char *name = strrchr(path, '\\');
    fprintf(file, "%08llX  %s+%lX\n", (unsigned long long)address, name ? name + 1 : "no module", (DWORD)(address - (DWORD_PTR)module));
}

static void write_stack(FILE *file, const CONTEXT *context)
{
    if (!context)
        return;
    fprintf(file, "\n[calls in our program]\n");
#ifdef _WIN64
    CONTEXT at = *context;
    for (int i = 0; i < SMALLEST_STACK && at.Rip; i++) {
        DWORD64 base, frame;
        void *data;
        write_place(file, at.Rip);
        RUNTIME_FUNCTION *function = RtlLookupFunctionEntry(at.Rip, &base, NULL);
        if (!function)
            break;
        RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, at.Rip, function, &at, &data, &frame, NULL);
    }
#else
    const DWORD *frame = (const DWORD *)(DWORD_PTR)context->Ebp;
    write_place(file, context->Eip);
    for (int i = 0; i < SMALLEST_STACK && !IsBadReadPtr(frame, 8); i++) {
        const DWORD *next = (const DWORD *)(DWORD_PTR)frame[0];
        write_place(file, frame[1]);
        if (next <= frame)
            break;
        frame = next;
    }
#endif
}

#else
static void write_stack(FILE *file, const void *exception)
{
    void *places[SMALLEST_STACK];
    if (!exception)
        return;
    fprintf(file, "\n[calls in our program]\n");
    fflush(file);
    backtrace_symbols_fd(places, backtrace(places, SMALLEST_STACK), fileno(file));
}
#endif

static void write_game(FILE *file)
{
    fprintf(file, "\n[game]\nfunction sub_%08X\n", g_cur_func);
    fprintf(file, "eax %08X ebx %08X ecx %08X edx %08X esi %08X edi %08X ebp %08X esp %08X\n", g_eax, g_ebx, g_ecx, g_edx, g_esi, g_edi, g_ebp, g_esp);
    fprintf(file, "last indirect calls, newest first:");
    for (uint32_t i = 1; i <= CALLS && i <= g_icall_count && i <= ICALL_TRACE_SIZE; i++)
        fprintf(file, "%s%08X", i % 8 == 1 ? "\n  " : " ", g_icall_trace[(g_icall_trace_idx - i) % ICALL_TRACE_SIZE]);
    fprintf(file, "\n");
}

static void write_system(FILE *file)
{
    fprintf(file, "\n[computer]\n%s, %d cores, %d MB\n", SDL_GetPlatform(), SDL_GetNumLogicalCPUCores(), SDL_GetSystemRAM());
#ifdef _WIN32
    OSVERSIONINFOW version = {.dwOSVersionInfoSize = sizeof version};
    LONG(WINAPI *real_version)(OSVERSIONINFOW *) = (LONG(WINAPI *)(OSVERSIONINFOW *))(void (*)(void))GetProcAddress(GetModuleHandleA("ntdll"), "RtlGetVersion");
    int brand[12] = {0};
    if (real_version)
        real_version(&version);
    for (int i = 0; i < 3; i++)
        __cpuid(brand + i * 4, (int)0x80000002 + i);
    fprintf(file, "Windows %lu.%lu.%lu\nprocessor %.48s\n", version.dwMajorVersion, version.dwMinorVersion, version.dwBuildNumber, (const char *)brand);
#endif
    fprintf(file, "graphics card %s\n", card[0] ? card : "unknown");
}

static void write_setting(void *file, const char *name, const char *value)
{
    fprintf(file, "%s = %s\n", name, value);
}

static bool is_path(const char *text)
{
    return (isalpha((unsigned char)text[0]) && text[1] == ':' && (text[2] == '\\' || text[2] == '/')) || (text[0] == '/' && isalpha((unsigned char)text[1]));
}

static const char *write_path(FILE *file, const char *path)
{
    const char *end = path + 2, *name = path;
    while (*end && strncmp(end, ": ", 2) && strncmp(end, ", ", 2))
        end++;
    for (const char *c = path; c < end; c++)
        if (*c == '\\' || *c == '/')
            name = c + 1;
    bool save = end - path > 4 && !_strnicmp(end - 4, ".sav", 4);
    fprintf(file, "%.*s", save ? 12 : (int)(end - name), save ? "<saved game>" : name);
    return end;
}

static void write_log(FILE *file)
{
    fprintf(file, "\n[last lines of the log]\n");
    for (int i = 0; i < LOG_KEPT; i++) {
        const char *line = log_kept(i);
        while (line && *line)
            if (is_path(line))
                line = write_path(file, line);
            else
                fputc(*line++, file);
        if (line)
            fputc('\n', file);
    }
}

static void report(const char *what, const char *kind, const void *exception)
{
    static SDL_AtomicInt once;
    FILE *file = SDL_SetAtomicInt(&once, 1) ? NULL : open_report();
    if (!file)
        return;
    fprintf(file, "Season Riders Recompiled " SR_VERSION ", engine %s, %s form%s\n%s\n", engine_info.engine, engine_info.form, options.original ? ", --original" : "", what);
    if (kind)
        fprintf(file, "%s\n", kind);
    fflush(file);
    write_game(file);
    fflush(file);
    write_stack(file, exception);
    fflush(file);
    write_system(file);
    fprintf(file, "\n[settings]\n");
    settings_write(write_setting, file);
    mods_blame();
    write_log(file);
    fclose(file);
}

void crash_report(const char *what)
{
    report(what, NULL, NULL);
}

#ifdef _WIN32
static LONG WINAPI filter(EXCEPTION_POINTERS *exception)
{
    const EXCEPTION_RECORD *record = exception->ExceptionRecord;
    char kind[96];
    unsigned long long place = record->NumberParameters > 1 ? record->ExceptionInformation[1] : 0;
    int length = snprintf(kind, sizeof kind, "%s %08lX", name_of(record->ExceptionCode), record->ExceptionCode);
    if (record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record->NumberParameters > 1)
        snprintf(kind + length, sizeof kind - (size_t)length, ", %s %llX", record->ExceptionInformation[0] == 8 ? "running" : record->ExceptionInformation[0] ? "writing" : "reading", place);
    report("The game crashed.", kind, exception->ContextRecord);
    log_line("crash %08lX at %p, address %llX, in sub_%08X", record->ExceptionCode, record->ExceptionAddress, place, g_cur_func);
    recomp_report_state("crash");
    log_leave(3);
}

static void gave_up(int number)
{
    (void)number;
    report("The game crashed.", "it gave up", NULL);
    log_line("crash: the game gave up, in sub_%08X", g_cur_func);
    recomp_report_state("crash");
    log_leave(3);
}

void crash_watch(void)
{
    ULONG spare = SPARE_STACK;
    signal(SIGABRT, gave_up);
    SetThreadStackGuarantee(&spare);
    SetUnhandledExceptionFilter(filter);
}
#else
static void handle(int number, siginfo_t *info, void *context)
{
    char kind[96];
    (void)context;
    snprintf(kind, sizeof kind, "%s at %p", strsignal(number), info->si_addr);
    signal(number, SIG_DFL);
    report("The game crashed.", kind, info);
    log_line("crash: %s, in sub_%08X", kind, g_cur_func);
    recomp_report_state("crash");
    log_leave(3);
}

void crash_watch(void)
{
    static const int numbers[] = {SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT};
    static char spare[SPARE_STACK];
    const stack_t stack = {.ss_sp = spare, .ss_size = sizeof spare};
    struct sigaction action = {.sa_sigaction = handle, .sa_flags = SA_SIGINFO | SA_ONSTACK};
    sigaltstack(&stack, NULL);
    for (size_t i = 0; i < SDL_arraysize(numbers); i++)
        sigaction(numbers[i], &action, NULL);
}
#endif
