#include "game_files.h"

#include <SDL3/SDL.h>
#include <string.h>

#include "archive.h"
#include "downloads.h"
#include "log.h"

#define PATH 1200
#define TEXTS_HEADER 16
#define TEXTS_NUMBERS 8

static SDL_Thread *worker;
static SDL_AtomicInt saved, to_save, stopped;
static char game_folder[600];

static bool is_sound(const char *name)
{
    size_t length = strlen(name);
    return length > 4 && !SDL_strcasecmp(name + length - 4, ".wav");
}

static void save_sounds(void)
{
    char path[PATH];
    archive_t archive;
    SDL_snprintf(path, sizeof path, "%s/data.csa", game_folder);
    if (!archive_open(&archive, path))
        return;
    int count = 0;
    for (int i = 0; i < archive.count; i++)
        count += is_sound(archive_name(&archive, i));
    SDL_SetAtomicInt(&to_save, SDL_max(count, 1));
    for (int i = 0; i < archive.count && !SDL_GetAtomicInt(&stopped); i++) {
        const char *name = archive_name(&archive, i), *plain = strrchr(name, '\\');
        size_t size;
        void *bytes = is_sound(name) ? archive_read(&archive, i, &size) : NULL;
        if (!bytes)
            continue;
        SDL_snprintf(path, sizeof path, "%s/" GAME_FILES_FOLDER "/%s", game_folder, plain ? plain + 1 : name);
        if (SDL_GetPathInfo(path, NULL) || download_write(path, bytes, size))
            SDL_AddAtomicInt(&saved, 1);
        SDL_free(bytes);
    }
    archive_close(&archive);
}

static Uint32 number_at(const Uint8 *place)
{
    Uint32 number;
    memcpy(&number, place, sizeof number);
    return SDL_Swap32LE(number);
}

static bool read_part(const Uint8 *data, size_t size, size_t *at, const char **text, Uint32 *length)
{
    if (*at + sizeof *length > size)
        return false;
    *length = number_at(data + *at);
    *text = (const char *)data + *at + sizeof *length;
    *at += sizeof *length + *length;
    return *length <= size && *at <= size;
}

static void write_text(SDL_IOStream *file, const char *text, Uint32 length)
{
    for (Uint32 i = 0; i < length; i++) {
        if (text[i] == '\n')
            SDL_WriteIO(file, "\\n", 2);
        else if (text[i] != '\r')
            SDL_WriteIO(file, text + i, 1);
    }
}

static SDL_EnumerationResult SDLCALL save_texts(void *data, const char *folder, const char *language)
{
    char path[PATH];
    size_t size, at = TEXTS_HEADER;
    const char *key, *text;
    Uint32 key_length, length;
    (void)data;
    SDL_snprintf(path, sizeof path, "%s%s/Word.pxw", folder, language);
    Uint8 *bytes = SDL_LoadFile(path, &size);
    SDL_snprintf(path, sizeof path, "%s/" GAME_FILES_FOLDER "/all texts %s.txt", game_folder, language);
    SDL_IOStream *file = bytes ? SDL_IOFromFile(path, "wb") : NULL;
    if (file)
        SDL_IOprintf(file, "# Put the lines you change into a file with the name texts.txt.\n[%s]\n", language);
    while (file && at + TEXTS_NUMBERS < size) {
        at += TEXTS_NUMBERS;
        if (!read_part(bytes, size, &at, &key, &key_length) || !read_part(bytes, size, &at, &text, &length))
            break;
        SDL_WriteIO(file, key, key_length);
        SDL_WriteIO(file, " = ", 3);
        write_text(file, text, length);
        SDL_WriteIO(file, "\n", 1);
    }
    if (file)
        SDL_CloseIO(file);
    SDL_free(bytes);
    return SDL_ENUM_CONTINUE;
}

static int SDLCALL work(void *unused)
{
    char path[PATH];
    (void)unused;
    SDL_snprintf(path, sizeof path, "%s/" GAME_FILES_FOLDER, game_folder);
    SDL_CreateDirectory(path);
    SDL_snprintf(path, sizeof path, "%s/languages", game_folder);
    SDL_EnumerateDirectory(path, save_texts, NULL);
    save_sounds();
    log_line("%d sounds of %s saved", SDL_GetAtomicInt(&saved), game_folder);
    SDL_SetAtomicInt(&to_save, 0);
    return 0;
}

bool game_files_save(const char *game)
{
    if (SDL_GetAtomicInt(&to_save))
        return false;
    SDL_WaitThread(worker, NULL);
    SDL_strlcpy(game_folder, game, sizeof game_folder);
    SDL_SetAtomicInt(&stopped, 0);
    SDL_SetAtomicInt(&saved, 0);
    SDL_SetAtomicInt(&to_save, 1);
    worker = SDL_CreateThread(work, "game files", NULL);
    return worker != NULL;
}

int game_files_saved(int *whole)
{
    *whole = SDL_GetAtomicInt(&to_save);
    return SDL_GetAtomicInt(&saved);
}

void game_files_stop(void)
{
    SDL_SetAtomicInt(&stopped, 1);
    SDL_WaitThread(worker, NULL);
    worker = NULL;
}
