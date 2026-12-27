#include "log.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#ifndef _WIN32
#include <unistd.h>
#endif

#include "system.h"

static char kept[LOG_KEPT][256];
static volatile LONG lines;

const char *log_kept(int number)
{
    LONG first = lines > LOG_KEPT ? lines - LOG_KEPT : 0;
    return first + number < lines ? kept[(first + number) % LOG_KEPT] : NULL;
}

static void keep_last_log(const char *path)
{
    char before[MAX_PATH];
    const char *end = strrchr(path, '.');
    if (!end || snprintf(before, sizeof before, "%.*s-previous%s", (int)(end - path), path, end) >= (int)sizeof before)
        return;
#ifdef _WIN32
    MoveFileExA(path, before, MOVEFILE_REPLACE_EXISTING);
#else
    rename(path, before);
#endif
}

bool log_open(const char *path)
{
    keep_last_log(path);
#ifdef _WIN32
    FILE *file = NULL;
    bool ok = !freopen_s(&file, path, "wN", stderr);
#else
    bool ok = freopen(path, "we", stderr) != NULL;
#endif
    if (!ok) {
        fprintf(stdout, "cannot write the log %s\n", path);
        return false;
    }
    setvbuf(stderr, NULL, _IONBF, 0);
    return true;
}

static void write_line(const char *format, va_list arguments)
{
    char text[1024];
    vsnprintf(text, sizeof text, format, arguments);
    LONG number = InterlockedIncrement(&lines) - 1;
    snprintf(kept[number % LOG_KEPT], sizeof kept[0], "[%8lu] %s", (unsigned long)GetTickCount(), text);
    fprintf(stderr, "[%8lu] %s\n", (unsigned long)GetTickCount(), text);
    fflush(stderr);
}

void log_line(const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    write_line(format, arguments);
    va_end(arguments);
}

void log_fatal(const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    write_line(format, arguments);
    va_end(arguments);
    log_leave(3);
}

void log_leave(int code)
{
#ifdef _WIN32
    TerminateProcess(GetCurrentProcess(), (UINT)code);
    for (;;)
        Sleep(INFINITE);
#else
    _exit(code);
#endif
}
