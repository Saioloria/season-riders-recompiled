#ifndef SR_ELSEWHERE_AFTER_H
#define SR_ELSEWHERE_AFTER_H

#ifndef _TRUNCATE
#define _TRUNCATE ((size_t)-1)
#endif
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#define _strdup strdup
#define strtok_s strtok_r
#define sscanf_s sscanf
#define _fseeki64 fseeko
#define _ftelli64 ftello

static inline int fopen_s(FILE **file, const char *path, const char *mode)
{
    *file = fopen(path, mode);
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
