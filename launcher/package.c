#include "package.h"

#include <SDL3/SDL.h>
#include <string.h>

#include "log.h"

#define END_SIZE 22
#define LONGEST_COMMENT 65535
#define END_MARK 0x06054B50u
#define ENTRY_MARK 0x02014B50u
#define FILE_MARK 0x04034B50u
#define ENTRY_SIZE 46
#define FILE_SIZE 30
#define FILES 2048
#define STORED 0
#define DEFLATED 8
#define LARGEST (256u << 20)
#define SECRET 1
#define SECRET_HEADER 12
#define CRC_TABLE 256

int stbi_zlib_decode_noheader_buffer(char *output, int output_size, const char *input, int input_size);

typedef struct {
    entry_t entry;
    uint32_t packed, sum, offset;
    int method;
    bool secret;
} file_t;

static file_t files[FILES];
static int count;
static SDL_IOStream *stream;
static Sint64 base;
static SDL_Mutex *reading;
static uint8_t *whole_file;
static uint32_t crc_table[CRC_TABLE];
static const uint8_t texmod_mask[2] = {0xA4, 0x3F};
static const uint8_t texmod_word[] = {0x73, 0x2A, 0x63, 0x7D, 0x5F, 0x0A, 0xA6, 0xBD, 0x7D, 0x65, 0x7E, 0x67, 0x61, 0x2A, 0x7F, 0x7F, 0x74, 0x61, 0x67, 0x5B, 0x60,
                                      0x70, 0x45, 0x74, 0x5C, 0x22, 0x74, 0x5D, 0x6E, 0x6A, 0x73, 0x41, 0x77, 0x6E, 0x46, 0x47, 0x77, 0x49, 0x0C, 0x4B, 0x46, 0x6F};

static uint32_t number(const uint8_t *data, int bytes)
{
    uint32_t value = 0;
    for (int i = bytes - 1; i >= 0; i--)
        value = value << 8 | data[i];
    return value;
}

static bool read_at(Sint64 place, void *data, size_t size)
{
    return SDL_SeekIO(stream, place, SDL_IO_SEEK_SET) == place && SDL_ReadIO(stream, data, size) == size;
}

static bool is_safe(const char *name)
{
    if (!name[0] || name[0] == '/' || strchr(name, '\\') || strchr(name, ':'))
        return false;
    for (const char *part = name; part; part = strchr(part, '/')) {
        part += *part == '/';
        if (!strncmp(part, "..", 2) && (!part[2] || part[2] == '/'))
            return false;
    }
    return true;
}

static int64_t time_of(uint32_t date)
{
    SDL_DateTime at = {.year = (int)(date >> 25) + 1980, .month = (int)(date >> 21 & 15), .day = (int)(date >> 16 & 31),
                       .hour = (int)(date >> 11 & 31), .minute = (int)(date >> 5 & 63), .second = (int)(date & 31) * 2};
    SDL_Time utc, back;
    SDL_DateTime local;
    if (!SDL_DateTimeToTime(&at, &utc) || !SDL_TimeToDateTime(utc, &local, true))
        return 0;
    at.utc_offset = local.utc_offset;
    return SDL_DateTimeToTime(&at, &back) ? back : 0;
}

static bool read_list(const uint8_t *list, uint32_t size, int entries)
{
    uint32_t at = 0;
    for (int i = 0; i < entries; i++) {
        const uint8_t *entry = list + at;
        if (at + ENTRY_SIZE > size || number(entry, 4) != ENTRY_MARK)
            return false;
        uint32_t length = number(entry + 28, 2), rest = number(entry + 30, 2) + number(entry + 32, 2);
        if (at + ENTRY_SIZE + length + rest > size || length >= sizeof files[0].entry.name)
            return false;
        at += ENTRY_SIZE + length + rest;
        if (length && entry[ENTRY_SIZE + length - 1] == '/')
            continue;
        if (count == FILES)
            return false;
        file_t *file = &files[count++];
        memcpy(file->entry.name, entry + ENTRY_SIZE, length);
        file->entry.name[length] = 0;
        file->secret = number(entry + 8, 2) & SECRET;
        file->method = (int)number(entry + 10, 2);
        file->entry.time = time_of(number(entry + 12, 4));
        file->sum = number(entry + 16, 4);
        file->packed = number(entry + 20, 4);
        file->entry.size = number(entry + 24, 4);
        file->offset = number(entry + 42, 4);
        if (!is_safe(file->entry.name) || file->packed > LARGEST || file->entry.size > LARGEST)
            return false;
    }
    return true;
}

static bool find_list(void)
{
    static uint8_t tail[END_SIZE + LONGEST_COMMENT];
    Sint64 whole = SDL_GetIOSize(stream), size = SDL_min(whole, (Sint64)sizeof tail);
    if (size < END_SIZE || !read_at(whole - size, tail, (size_t)size))
        return false;
    for (Sint64 i = size - END_SIZE; i >= 0; i--) {
        if (number(tail + i, 4) != END_MARK)
            continue;
        uint32_t list_size = number(tail + i + 12, 4), list_at = number(tail + i + 16, 4);
        Sint64 end = whole - size + i;
        base = end - list_size - list_at;
        uint8_t *list = base >= 0 && list_size < LARGEST ? SDL_malloc(list_size + 1) : NULL;
        bool ok = list && read_at(end - list_size, list, list_size) && read_list(list, list_size, (int)number(tail + i + 10, 2));
        SDL_free(list);
        return ok;
    }
    return false;
}

void package_close(void)
{
    if (stream)
        SDL_CloseIO(stream);
    stream = NULL;
    SDL_free(whole_file);
    whole_file = NULL;
    count = 0;
}

bool package_open(const char *path)
{
    package_close();
    reading = reading ? reading : SDL_CreateMutex();
    stream = SDL_IOFromFile(path, "rb");
    if (stream && find_list())
        return true;
    count = 0;
    return false;
}

static void take_note(const uint8_t *text, size_t length, char *note, size_t size)
{
    size_t used = 0;
    for (size_t i = 0; i < length && text[i] && used + 1 < size; i++)
        if ((text[i] >= ' ' && text[i] < 127) || text[i] == '\n')
            note[used++] = (char)text[i];
    note[used] = 0;
}

bool package_open_texmod(const char *path, char *note, size_t size)
{
    size_t length = 0;
    SDL_PathInfo info;
    package_close();
    *note = 0;
    reading = reading ? reading : SDL_CreateMutex();
    whole_file = SDL_GetPathInfo(path, &info) && info.size <= LARGEST ? SDL_LoadFile(path, &length) : NULL;
    for (size_t i = 0; whole_file && i < length; i++)
        whole_file[i] ^= texmod_mask[i & 1];
    stream = whole_file ? SDL_IOFromConstMem(whole_file, length) : NULL;
    if (!stream || !find_list()) {
        package_close();
        return false;
    }
    for (size_t end = length - END_SIZE + 1; end-- > 0;) {
        if (number(whole_file + end, 4) != END_MARK)
            continue;
        take_note(whole_file + end + END_SIZE, length - end - END_SIZE, note, size);
        break;
    }
    return true;
}

int package_count(void)
{
    return count;
}

entry_t package_entry(int file)
{
    return files[file].entry;
}

int64_t package_start(void)
{
    return base;
}

uint64_t package_size(void)
{
    uint64_t size = 0;
    for (int i = 0; i < count; i++)
        size += files[i].entry.size;
    return size;
}

static uint32_t mix(uint32_t sum, uint8_t byte)
{
    return sum >> 8 ^ crc_table[(sum ^ byte) & 255];
}

static void stir(uint32_t keys[3], uint8_t byte)
{
    keys[0] = mix(keys[0], byte);
    keys[1] = (keys[1] + (keys[0] & 255)) * 134775813u + 1;
    keys[2] = mix(keys[2], (uint8_t)(keys[1] >> 24));
}

static void decrypt(uint8_t *data, size_t size)
{
    uint32_t keys[3] = {0x12345678u, 0x23456789u, 0x34567890u};
    for (uint32_t i = 0; i < CRC_TABLE && !crc_table[CRC_TABLE - 1]; i++) {
        uint32_t value = i;
        for (int bit = 0; bit < 8; bit++)
            value = value & 1 ? value >> 1 ^ 0xEDB88320u : value >> 1;
        crc_table[i] = value;
    }
    for (size_t i = 0; i < sizeof texmod_word; i++)
        stir(keys, texmod_word[i]);
    for (size_t i = 0; i < size; i++) {
        uint32_t part = (keys[2] | 2) & 0xFFFF;
        data[i] ^= (uint8_t)(part * (part ^ 1) >> 8);
        stir(keys, data[i]);
    }
}

static bool unpack(const file_t *file, uint8_t *output)
{
    uint8_t header[FILE_SIZE];
    Sint64 at = base + file->offset;
    if (!read_at(at, header, sizeof header) || number(header, 4) != FILE_MARK)
        return false;
    at += FILE_SIZE + number(header + 26, 2) + number(header + 28, 2);
    if (file->method == STORED && !file->secret)
        return file->packed == file->entry.size && read_at(at, output, file->packed);
    uint32_t skipped = file->secret ? SECRET_HEADER : 0, size = file->packed - skipped;
    char *packed = (file->method == DEFLATED || file->method == STORED) && file->packed >= skipped ? SDL_malloc(file->packed + 1) : NULL;
    bool ok = packed && read_at(at, packed, file->packed);
    if (ok && file->secret)
        decrypt((uint8_t *)packed, file->packed);
    if (ok && file->method == STORED) {
        ok = size == file->entry.size;
        if (ok)
            memcpy(output, packed + skipped, size);
    } else if (ok) {
        ok = stbi_zlib_decode_noheader_buffer((char *)output, (int)file->entry.size, packed + skipped, (int)size) == (int)file->entry.size;
    }
    SDL_free(packed);
    return ok;
}

void *package_read(int wanted)
{
    const file_t *file = &files[wanted];
    uint8_t *output = SDL_malloc((size_t)file->entry.size + 1);
    if (!output)
        return NULL;
    SDL_LockMutex(reading);
    bool ok = unpack(file, output);
    SDL_UnlockMutex(reading);
    if (ok && SDL_crc32(0, output, file->entry.size) == file->sum) {
        output[file->entry.size] = 0;
        return output;
    }
    log_line("%s in the package is damaged", file->entry.name);
    SDL_free(output);
    return NULL;
}

void *package_find(const char *name, size_t *size)
{
    for (int i = 0; i < count; i++) {
        if (strcmp(files[i].entry.name, name))
            continue;
        *size = files[i].entry.size;
        return package_read(i);
    }
    return NULL;
}
