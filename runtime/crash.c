#include "crash.h"

#include <ctype.h>
#include <intrin.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "crash_report.h"
#include "engine_info.h"
#include "log.h"
#include "options.h"
#include "recomp_types.h"
#include "settings.h"

#define KEPT 6
#define CALLS 40
#define SMALLEST_STACK 32

static char card[160];

void crash_note_card(const char *name, unsigned megabytes)
{
    snprintf(card, sizeof card, "%s, %u MB", name, megabytes);
}

static void remove_oldest(const char *folder)
{
    char pattern[MAX_PATH], oldest[MAX_PATH] = "";
    WIN32_FIND_DATAA found;
    int count = 0;
    snprintf(pattern, sizeof pattern, "%s\\crash *.txt", folder);
    HANDLE search = FindFirstFileA(pattern, &found);
    if (search == INVALID_HANDLE_VALUE)
        return;
    do {
        count++;
        if (!oldest[0] || strcmp(found.cFileName, oldest) < 0)
            strcpy_s(oldest, sizeof oldest, found.cFileName);
    } while (FindNextFileA(search, &found));
    FindClose(search);
    if (count < KEPT)
        return;
    snprintf(pattern, sizeof pattern, "%s\\%s", folder, oldest);
    DeleteFileA(pattern);
}

static FILE *open_report(void)
{
    char folder[MAX_PATH], path[MAX_PATH];
    SYSTEMTIME now;
    FILE *file = NULL;
    snprintf(folder, sizeof folder, "%s", options.log[0] ? options.log : ".\\x");
    char *end = strrchr(folder, '\\');
    if (!end || end - folder + sizeof CRASH_FOLDER + 1 >= sizeof folder)
        return NULL;
    strcpy_s(end + 1, sizeof folder - (size_t)(end + 1 - folder), CRASH_FOLDER);
    CreateDirectoryA(folder, NULL);
    remove_oldest(folder);
    GetLocalTime(&now);
    snprintf(path, sizeof path, "%s\\crash %04u-%02u-%02u %02u.%02u.%02u.txt", folder, now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond);
    return fopen_s(&file, path, "w") ? NULL : file;
}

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
    fprintf(file, "%08lX  %s+%lX\n", (DWORD)address, name ? name + 1 : "no module", (DWORD)(address - (DWORD_PTR)module));
}

static void write_stack(FILE *file, const CONTEXT *context)
{
    const DWORD *frame = (const DWORD *)(DWORD_PTR)context->Ebp;
    fprintf(file, "\n[calls in our program]\n");
    write_place(file, context->Eip);
    for (int i = 0; i < SMALLEST_STACK && !IsBadReadPtr(frame, 8); i++) {
        const DWORD *next = (const DWORD *)(DWORD_PTR)frame[0];
        write_place(file, frame[1]);
        if (next <= frame)
            break;
        frame = next;
    }
}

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
    OSVERSIONINFOW version = {.dwOSVersionInfoSize = sizeof version};
    MEMORYSTATUSEX memory = {.dwLength = sizeof memory};
    int brand[12] = {0};
    LONG(WINAPI *real_version)(OSVERSIONINFOW *) = (LONG(WINAPI *)(OSVERSIONINFOW *))(void (*)(void))GetProcAddress(GetModuleHandleA("ntdll"), "RtlGetVersion");
    if (real_version)
        real_version(&version);
    GlobalMemoryStatusEx(&memory);
    for (int i = 0; i < 3; i++)
        __cpuid(brand + i * 4, (int)0x80000002 + i);
    fprintf(file, "\n[computer]\nWindows %lu.%lu.%lu\nprocessor %.48s\nmemory %llu MB, %llu MB free\ngraphics card %s\n", version.dwMajorVersion,
            version.dwMinorVersion, version.dwBuildNumber, (const char *)brand, memory.ullTotalPhys >> 20, memory.ullAvailPhys >> 20,
            card[0] ? card : "unknown");
}

static void write_setting(void *file, const char *name, const char *value)
{
    fprintf(file, "%s = %s\n", name, value);
}

static bool is_path(const char *text)
{
    return isalpha((unsigned char)text[0]) && text[1] == ':' && (text[2] == '\\' || text[2] == '/');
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

void crash_report(const char *what, const EXCEPTION_POINTERS *exception)
{
    static volatile LONG once;
    FILE *file = InterlockedExchange(&once, 1) ? NULL : open_report();
    if (!file)
        return;
    fprintf(file, "Season Riders Recompiled " SR_VERSION ", engine %s, %s form%s\n%s\n", engine_info.engine, engine_info.form, options.original ? ", --original" : "", what);
    if (exception) {
        const EXCEPTION_RECORD *record = exception->ExceptionRecord;
        fprintf(file, "%s %08lX", name_of(record->ExceptionCode), record->ExceptionCode);
        if (record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && record->NumberParameters > 1)
            fprintf(file, ", %s %08lX", record->ExceptionInformation[0] == 8 ? "running" : record->ExceptionInformation[0] ? "writing" : "reading",
                    (DWORD)record->ExceptionInformation[1]);
        fprintf(file, "\n");
        fflush(file);
        write_game(file);
        fflush(file);
        write_stack(file, exception->ContextRecord);
    } else {
        write_game(file);
    }
    fflush(file);
    write_system(file);
    fprintf(file, "\n[settings]\n");
    settings_write(write_setting, file);
    write_log(file);
    fclose(file);
}

LONG WINAPI crash_filter(EXCEPTION_POINTERS *exception)
{
    const EXCEPTION_RECORD *record = exception->ExceptionRecord;
    crash_report("The game crashed.", exception);
    log_line("crash %08lX at %p, address %08lX, in sub_%08X", record->ExceptionCode, record->ExceptionAddress,
             record->NumberParameters > 1 ? (DWORD)record->ExceptionInformation[1] : 0, g_cur_func);
    recomp_report_state("crash");
    TerminateProcess(GetCurrentProcess(), 3);
    return EXCEPTION_EXECUTE_HANDLER;
}
