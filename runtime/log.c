#include "log.h"

#include <stdarg.h>
#include <stdio.h>
#include <windows.h>

bool log_open(const char *path)
{
    FILE *file = NULL;
    if (freopen_s(&file, path, "w", stderr)) {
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
