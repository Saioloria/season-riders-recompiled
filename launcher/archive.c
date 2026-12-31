#include "archive.h"

#include <string.h>

#include "log.h"

#define MAGIC "GEEK"
#define HEADER 20
#define COUNT 16
#define ENTRY 0x88
#define NAME 8
#define MOST_ENTRIES 200000
#define DDS_SIZE 128
#define DDS_WITHIN 512
#define DDS_HEIGHT 12
#define DDS_WIDTH 16
#define DDS_KIND 80
#define DDS_BITS 88
#define DDS_RED 92
#define PACKED 4
#define LARGEST 4096

static Uint32 number_at(const char *bytes)
{
    Uint32 value;
    memcpy(&value, bytes, sizeof value);
    return SDL_Swap32LE(value);
}

void archive_close(archive_t *archive)
{
    if (archive->file)
        SDL_CloseIO(archive->file);
    SDL_free(archive->table);
    *archive = (archive_t){0};
}

static bool read_table(archive_t *archive)
{
    char header[HEADER];
    archive->size = SDL_GetIOSize(archive->file);
    if (SDL_ReadIO(archive->file, header, sizeof header) != sizeof header || memcmp(header, MAGIC, 4))
        return false;
    Uint32 count = number_at(header + COUNT);
    if (!count || count > MOST_ENTRIES || HEADER + (Sint64)count * ENTRY > archive->size)
        return false;
    archive->count = (int)count;
    archive->table = SDL_malloc((size_t)count * ENTRY);
    return archive->table && SDL_ReadIO(archive->file, archive->table, (size_t)count * ENTRY) == (size_t)count * ENTRY;
}

bool archive_open(archive_t *archive, const char *path)
{
    *archive = (archive_t){.file = SDL_IOFromFile(path, "rb")};
    if (archive->file && read_table(archive)) {
        for (int i = 0; i < archive->count; i++)
            archive->table[(size_t)(i + 1) * ENTRY - 1] = 0;
        return true;
    }
    log_line("%s is no archive that the launcher can read", path);
    archive_close(archive);
    return false;
}

const char *archive_name(const archive_t *archive, int number)
{
    return archive->table + (size_t)number * ENTRY + NAME;
}

int archive_find(const archive_t *archive, const char *name)
{
    for (int i = 0; i < archive->count; i++)
        if (!SDL_strcasecmp(archive_name(archive, i), name))
            return i;
    return -1;
}

static SDL_Surface *decode(const char *data, size_t size)
{
    size_t start = 0;
    while (start + DDS_SIZE < size && start < DDS_WITHIN && memcmp(data + start, "DDS ", 4))
        start++;
    if (start + DDS_SIZE >= size || memcmp(data + start, "DDS ", 4))
        return NULL;
    const char *header = data + start;
    Uint32 width = number_at(header + DDS_WIDTH), height = number_at(header + DDS_HEIGHT);
    if (!width || !height || width > LARGEST || height > LARGEST || number_at(header + DDS_KIND) & PACKED ||
        number_at(header + DDS_BITS) != 32 || number_at(header + DDS_RED) != 0xFF0000 ||
        start + DDS_SIZE + (size_t)width * height * 4 > size)
        return NULL;
    SDL_Surface *view = SDL_CreateSurfaceFrom((int)width, (int)height, SDL_PIXELFORMAT_ARGB8888, (void *)(header + DDS_SIZE), (int)width * 4);
    SDL_Surface *picture = view ? SDL_ConvertSurface(view, SDL_PIXELFORMAT_ABGR8888) : NULL;
    SDL_DestroySurface(view);
    return picture;
}

void *archive_read(const archive_t *archive, int number, size_t *size)
{
    if (number < 0 || number >= archive->count)
        return NULL;
    const char *entry = archive->table + (size_t)number * ENTRY;
    Uint32 start = number_at(entry);
    *size = number_at(entry + 4);
    if (!*size || (Sint64)start + (Sint64)*size > archive->size)
        return NULL;
    char *data = SDL_malloc(*size);
    if (data && SDL_SeekIO(archive->file, start, SDL_IO_SEEK_SET) == start && SDL_ReadIO(archive->file, data, *size) == *size)
        return data;
    SDL_free(data);
    return NULL;
}

SDL_Surface *archive_picture(const archive_t *archive, int number)
{
    size_t size;
    char *data = archive_read(archive, number, &size);
    SDL_Surface *picture = data && size >= DDS_SIZE ? decode(data, size) : NULL;
    SDL_free(data);
    if (!picture && number >= 0 && number < archive->count)
        log_line("the launcher cannot read %s", archive_name(archive, number));
    return picture;
}
