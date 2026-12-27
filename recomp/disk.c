#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "disk.h"

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#include <wchar.h>

static wchar_t *widen(const char *text)
{
    const unsigned char *from = (const unsigned char *)text;
    wchar_t *wide = malloc((strlen(text) + 1) * sizeof *wide);
    size_t count = 0;
    while (wide && *from) {
        uint32_t letter = *from++;
        int more = letter >= 0xF0 ? 3 : letter >= 0xE0 ? 2 : letter >= 0xC0 ? 1 : 0;
        if (more)
            letter &= 0x3Fu >> more;
        for (; more && (*from & 0xC0) == 0x80; more--)
            letter = letter << 6 | (*from++ & 0x3Fu);
        if (letter > 0xFFFF) {
            wide[count++] = (wchar_t)(0xD7C0 + (letter >> 10));
            letter = 0xDC00 + (letter & 0x3FF);
        }
        wide[count++] = (wchar_t)letter;
    }
    if (wide)
        wide[count] = 0;
    return wide;
}

FILE *disk_open(const char *path, const char *mode)
{
    wchar_t *wide = widen(path), *how = widen(mode);
    FILE *file = NULL;
    if (wide && how && _wfopen_s(&file, wide, how))
        file = NULL;
    free(wide);
    free(how);
    return file;
}

bool disk_remove(const char *path)
{
    wchar_t *wide = widen(path);
    bool removed = wide && !_wremove(wide);
    free(wide);
    return removed;
}

static bool make_one(const char *path)
{
    wchar_t *wide = widen(path);
    bool made = wide && (!_wmkdir(wide) || errno == EEXIST);
    free(wide);
    return made;
}
#else
#include <sys/stat.h>

FILE *disk_open(const char *path, const char *mode)
{
    return fopen(path, mode);
}

bool disk_remove(const char *path)
{
    return !remove(path);
}

static bool make_one(const char *path)
{
    return !mkdir(path, 0777) || errno == EEXIST;
}
#endif

char *disk_read(const char *path, size_t *size)
{
    size_t count = 0, room = 1u << 16;
    FILE *file = disk_open(path, "rb");
    char *data = file ? malloc(room + 1) : NULL;
    while (data) {
        count += fread(data + count, 1, room - count, file);
        if (count < room)
            break;
        char *larger = room > SIZE_MAX / 2 - 1 ? NULL : realloc(data, room * 2 + 1);
        if (!larger)
            free(data);
        data = larger;
        room *= 2;
    }
    if (data && ferror(file)) {
        free(data);
        data = NULL;
    }
    if (file)
        fclose(file);
    if (data)
        data[count] = 0;
    if (size)
        *size = data ? count : 0;
    return data;
}

static bool write_as(const char *path, const char *mode, const char *data, size_t size)
{
    FILE *file = disk_open(path, mode);
    if (!file)
        return false;
    bool written = fwrite(data, 1, size, file) == size;
    return !fclose(file) && written;
}

bool disk_write_text(const char *path, const char *data, size_t size)
{
    return write_as(path, "w", data, size);
}

bool disk_write(const char *path, const char *data, size_t size)
{
    return write_as(path, "wb", data, size);
}

bool disk_make_folder(const char *path)
{
    size_t length = strlen(path);
    char *part = malloc(length + 1);
    if (!part)
        return false;
    memcpy(part, path, length + 1);
    for (size_t i = 1; i < length; i++) {
        if (path[i] != '/' && path[i] != '\\')
            continue;
        part[i] = 0;
        make_one(part);
        part[i] = path[i];
    }
    bool made = make_one(part);
    free(part);
    return made;
}
