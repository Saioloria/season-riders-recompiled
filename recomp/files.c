#include "files.h"

#include <stdlib.h>
#include <string.h>

#include "digest.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/statvfs.h>
#endif

#define PART (1u << 20)


char *files_path(const char *format, ...)
{
    char *path = NULL;
    va_list arguments;
    va_start(arguments, format);
    if (SDL_vasprintf(&path, format, arguments) < 0)
        abort();
    va_end(arguments);
    return path;
}

char *files_program(char *path)
{
#ifdef _WIN32
    for (char *at = path; *at; at++)
        if (*at == '/')
            *at = '\\';
#endif
    return path;
}

bool files_exist(const char *path)
{
    return SDL_GetPathInfo(path, NULL);
}

bool files_is_folder(const char *path)
{
    SDL_PathInfo info;
    return SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_DIRECTORY;
}

uint64_t files_size(const char *path)
{
    SDL_PathInfo info;
    return SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_FILE ? info.size : 0;
}

const char *files_name(const char *path)
{
    const char *name = path;
    for (const char *at = path; *at; at++)
        if (*at == '/' || *at == '\\')
            name = at + 1;
    return name;
}

bool files_make_parent(const char *path)
{
    char *folder = SDL_strdup(path);
    folder[files_name(path) - path] = 0;
    bool ok = SDL_CreateDirectory(folder);
    SDL_free(folder);
    return ok;
}

bool files_copy(const char *from, const char *to)
{
    return files_make_parent(to) && SDL_CopyFile(from, to);
}

static SDL_EnumerationResult SDLCALL remove_entry(void *ok, const char *folder, const char *name)
{
    char *path = files_path("%s%s", folder, name);
    if (!files_remove_tree(path))
        *(bool *)ok = false;
    SDL_free(path);
    return SDL_ENUM_CONTINUE;
}

static bool is_link(const char *path)
{
#ifdef _WIN32
    WCHAR *wide = (WCHAR *)SDL_iconv_string("UTF-16LE", "UTF-8", path, SDL_strlen(path) + 1);
    DWORD kind = wide ? GetFileAttributesW(wide) : INVALID_FILE_ATTRIBUTES;
    SDL_free(wide);
    return kind != INVALID_FILE_ATTRIBUTES && kind & FILE_ATTRIBUTE_REPARSE_POINT;
#else
    (void)path;
    return false;
#endif
}

bool files_remove_tree(const char *path)
{
    bool ok = true;
    if (files_is_folder(path) && !is_link(path))
        SDL_EnumerateDirectory(path, remove_entry, &ok);
    return SDL_RemovePath(path) && ok;
}

static int SDLCALL compare_names(const void *a, const void *b)
{
    return SDL_strcasecmp(*(char *const *)a, *(char *const *)b);
}

static bool fits(const char *path, const char *wanted)
{
    const char *name = files_name(path);
    size_t length = strlen(name), ending = strlen(wanted);
    if (wanted[0] == '*')
        return length >= ending - 1 && !SDL_strcasecmp(name + length - (ending - 1), wanted + 1);
    return !SDL_strcasecmp(name, wanted);
}

char *files_find(const char *folder, const char *name)
{
    int count = 0;
    char *found = NULL, **names = SDL_GlobDirectory(folder, NULL, 0, &count);
    if (names)
        SDL_qsort(names, (size_t)count, sizeof *names, compare_names);
    for (int i = 0; i < count && !found; i++) {
        char *path = files_path("%s/%s", folder, names[i]);
        if (fits(path, name) && !files_is_folder(path))
            found = path;
        else
            SDL_free(path);
    }
    SDL_free(names);
    return found;
}

bool files_hash(const char *path, char text[65])
{
    digest_t digest;
    SDL_IOStream *file = SDL_IOFromFile(path, "rb");
    uint8_t *part = file ? SDL_malloc(PART) : NULL;
    if (!part) {
        SDL_CloseIO(file);
        return false;
    }
    sha256_start(&digest);
    for (size_t size; (size = SDL_ReadIO(file, part, PART)) > 0;)
        sha256_add(&digest, part, size);
    bool ok = SDL_GetIOStatus(file) == SDL_IO_STATUS_EOF;
    sha256_end(&digest, text);
    SDL_free(part);
    SDL_CloseIO(file);
    return ok;
}

char *files_read(const char *path, size_t *size)
{
    return SDL_LoadFile(path, size);
}

bool files_write(const char *path, const char *text)
{
    return SDL_SaveFile(path, text, strlen(text));
}

uint64_t files_free_space(const char *folder)
{
#ifdef _WIN32
    ULARGE_INTEGER space = {0};
    WCHAR *wide = (WCHAR *)SDL_iconv_string("UTF-16LE", "UTF-8", folder, SDL_strlen(folder) + 1);
    if (!wide || !GetDiskFreeSpaceExW(wide, &space, NULL, NULL))
        space.QuadPart = 0;
    SDL_free(wide);
    return space.QuadPart;
#else
    struct statvfs space;
    return statvfs(folder, &space) ? 0 : (uint64_t)space.f_bavail * space.f_frsize;
#endif
}

uint32_t files_number(const uint8_t *data, int bytes)
{
    uint32_t value = 0;
    for (int i = bytes - 1; i >= 0; i--)
        value = value << 8 | data[i];
    return value;
}

uint32_t files_stamp(const char *path)
{
    static uint8_t part[1 << 16];
    uint64_t mark = 14695981039346656037ull, word;
    SDL_IOStream *file = SDL_IOFromFile(path, "rb");
    size_t size;
    if (!file)
        return 0;
    while ((size = SDL_ReadIO(file, part, sizeof part)) > 0)
        for (size_t i = 0; i < size; i += sizeof word) {
            word = 0;
            memcpy(&word, part + i, SDL_min(sizeof word, size - i));
            mark = (mark ^ word) * 1099511628211ull;
            mark ^= mark >> 32;
        }
    SDL_CloseIO(file);
    return (uint32_t)mark | 1u;
}
