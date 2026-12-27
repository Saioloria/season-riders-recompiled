#ifndef SR_SYSTEM_H
#define SR_SYSTEM_H

#ifdef _WIN32
#include <windows.h>
#define FOLDER_MARK "\\"
#elif defined(SR_GAME_ELSEWHERE)
#include <windows.h>
#define FOLDER_MARK "/"
#else
#include <SDL3/SDL.h>
#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#define FOLDER_MARK "/"
#define MAX_PATH 1024
#define WINAPI
#define CALLBACK
#define TRUE 1
#define FALSE 0
#define _TRUNCATE ((size_t)-1)
#define ARRAYSIZE(array) (sizeof(array) / sizeof((array)[0]))
#ifndef min
#define min(a, b) ((a) < (b) ? (a) : (b))
#define max(a, b) ((a) > (b) ? (a) : (b))
#endif

typedef uint8_t BYTE;
typedef uint16_t WORD;
typedef uint32_t DWORD, UINT;
typedef int32_t LONG;
typedef int BOOL;

static inline DWORD GetTickCount(void)
{
    return (DWORD)SDL_GetTicks();
}

static inline void Sleep(DWORD milliseconds)
{
    SDL_Delay(milliseconds);
}

static inline LONG InterlockedIncrement(volatile LONG *value)
{
    return __atomic_add_fetch(value, 1, __ATOMIC_SEQ_CST);
}

static inline int fopen_s(FILE **file, const char *path, const char *mode)
{
    *file = fopen(path, mode);
    return *file ? 0 : errno;
}

static inline int strcpy_s(char *target, size_t size, const char *source)
{
    return SDL_strlcpy(target, source, size) >= size;
}

static inline int strncpy_s(char *target, size_t size, const char *source, size_t count)
{
    size_t length = strnlen(source, min(count, size - 1));
    memcpy(target, source, length);
    target[length] = 0;
    return 0;
}

#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#endif

#endif
