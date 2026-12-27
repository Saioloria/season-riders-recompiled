#ifndef SR_ELSEWHERE_WINDOWS_H
#define SR_ELSEWHERE_WINDOWS_H

#define key_t unix_key_t
#include <SDL3/SDL.h>

#include <errno.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/types.h>
#undef key_t

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include_next <windows.h>
#include <mmsystem.h>

#ifndef _TRUNCATE
#define _TRUNCATE ((size_t)-1)
#endif
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#define _strdup strdup
#define _snprintf snprintf
#define strtok_s strtok_r
#define sscanf_s sscanf
#define _fseeki64 fseeko64
#define _ftelli64 ftello64
#define fopen file_open_here
#define remove file_remove_here
#define rename file_rename_here

FILE *file_open_here(const char *path, const char *mode);
int file_remove_here(const char *path);
int file_rename_here(const char *from, const char *to);

static inline int fopen_s(FILE **file, const char *path, const char *mode)
{
    *file = file_open_here(path, mode);
    return *file ? 0 : errno;
}

static inline int strcpy_s(char *target, size_t size, const char *source)
{
    return SDL_strlcpy(target, source, size) >= size;
}

static inline int strcat_s(char *target, size_t size, const char *source)
{
    return SDL_strlcat(target, source, size) >= size;
}

static inline int strncpy_s(char *target, size_t size, const char *source, size_t count)
{
    size_t length = strnlen(source, count < size - 1 ? count : size - 1);
    memmove(target, source, length);
    target[length] = 0;
    return 0;
}

#endif
