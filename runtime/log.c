#include "log.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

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
    MoveFileExA(path, before, MOVEFILE_REPLACE_EXISTING);
}

bool log_open(const char *path)
{
    FILE *file = NULL;
    keep_last_log(path);
    if (freopen_s(&file, path, "wN", stderr)) {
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
    snprintf(kept[number % LOG_KEPT], sizeof kept[0], "[%8lu] %s", GetTickCount(), text);
    fprintf(stderr, "[%8lu] %s\n", GetTickCount(), text);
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
    TerminateProcess(GetCurrentProcess(), 3);
    for (;;)
        Sleep(INFINITE);
}
