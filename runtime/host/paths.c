#include "paths.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#ifdef __APPLE__
#include <sys/mount.h>
#include <sys/param.h>
#endif

#include "log.h"
#include "options.h"
#include "system.h"
#include "win32hle.h"

#define FIRST_DISC 'M'
#define DISCS 6
#define TEST_DISC 'R'
#define TEXTS "season-riders-"

static char temporary[MAX_PATH], texts[MAX_PATH];
static char discs[DISCS + 1];

static void add_disc(const char *folder)
{
    size_t count = strlen(discs);
    char letter = options.disc[0] ? TEST_DISC : (char)(FIRST_DISC + (int)count);
    if (count == DISCS)
        return;
    discs[count] = letter;
    hle_set_drive(letter, folder);
    log_line("disc: %s", folder);
}

#ifdef _WIN32
static void find_discs(void)
{
    char names[512];
    DWORD length = GetLogicalDriveStringsA(sizeof names, names);
    for (const char *name = names; length < sizeof names && name < names + length && *name; name += strlen(name) + 1)
        if (GetDriveTypeA(name) == DRIVE_CDROM && GetFileAttributesA(name) != INVALID_FILE_ATTRIBUTES)
            add_disc(name);
}
#elif defined(__APPLE__)
static void find_discs(void)
{
    struct statfs *mounted;
    int count = getmntinfo(&mounted, MNT_NOWAIT);
    for (int i = 0; i < count; i++)
        if (!strcmp(mounted[i].f_fstypename, "cd9660") || !strcmp(mounted[i].f_fstypename, "udf"))
            add_disc(mounted[i].f_mntonname);
}
#else
static void find_discs(void)
{
    char line[1024], place[512], kind[32];
    FILE *file = fopen("/proc/self/mounts", "r");
    while (file && fgets(line, sizeof line, file)) {
        if (sscanf(line, "%*s %511s %31s", place, kind) != 2 || (strcmp(kind, "iso9660") && strcmp(kind, "udf")))
            continue;
        char *to = place;
        for (const char *from = place; *from; to++) {
            unsigned letter;
            bool written = from[0] == '\\' && sscanf(from + 1, "%3o", &letter) == 1;
            *to = written ? (char)letter : *from;
            from += written ? 4 : 1;
        }
        *to = 0;
        add_disc(place);
    }
    if (file)
        fclose(file);
}
#endif

static void find_temporary(void)
{
#ifdef _WIN32
    DWORD length = GetTempPathA(sizeof temporary, temporary);
    if (!length || length >= sizeof temporary)
        strcpy(temporary, ".");
#else
    const char *chosen = SDL_getenv("TMPDIR");
    SDL_strlcpy(temporary, chosen ? chosen : "/tmp", sizeof temporary);
#endif
    size_t used = strlen(temporary);
    if (used > 3 && (temporary[used - 1] == '\\' || temporary[used - 1] == '/'))
        temporary[used - 1] = 0;
}

static SDL_EnumerationResult SDLCALL remove_old(void *unused, const char *folder, const char *name)
{
    char path[MAX_PATH];
    size_t length = strlen(name);
    (void)unused;
    if (!strncmp(name, TEXTS, strlen(TEXTS)) && length > 4 && !strcmp(name + length - 4, ".pxw") && snprintf(path, sizeof path, "%s%s", folder, name) < (int)sizeof path)
        SDL_RemovePath(path);
    return SDL_ENUM_CONTINUE;
}

static bool find_user(void)
{
    if (options.user[0])
        return true;
#ifdef _WIN32
    const char *found = SDL_getenv("LOCALAPPDATA");
    if (found)
        SDL_strlcpy(options.user, found, sizeof options.user);
#else
    char *found = SDL_GetPrefPath(NULL, "Season Riders Recompiled");
    if (found)
        SDL_strlcpy(options.user, found, sizeof options.user);
    SDL_free(found);
#endif
    return options.user[0] != 0;
}

bool paths_start(void)
{
    find_temporary();
    SDL_EnumerateDirectory(temporary, remove_old, NULL);
    snprintf(texts, sizeof texts, "%s" FOLDER_MARK TEXTS "%llu.pxw", temporary, (unsigned long long)SDL_GetPerformanceCounter());
    if (!find_user() || !SDL_CreateDirectory(options.user))
        return false;
    hle_set_drive(PATHS_GAME[0], options.game);
    hle_set_drive(PATHS_USER[0], options.user);
    hle_set_drive('T', temporary);
    if (options.disc[0])
        add_disc(options.disc);
    else if (!options.seconds)
        find_discs();
    return true;
}

static void change(char *path, char from, char to)
{
    for (; *path; path++)
        if (*path == from)
            *path = to;
}

void paths_to_host(const char *guest, char *host, size_t size)
{
    hle_host_path(guest, host, size);
#ifdef _WIN32
    change(host, '/', '\\');
#endif
}

void paths_to_guest(const char *host, char *guest, size_t size)
{
    char own[MAX_PATH];
    SDL_strlcpy(own, host, sizeof own);
    change(own, '\\', '/');
    hle_guest_path(own, guest, size);
}

void paths_of_texts(char *path, size_t size)
{
    SDL_strlcpy(path, texts, size);
}

void paths_forget_texts(void)
{
    SDL_RemovePath(texts);
}

int paths_drives(char *names)
{
    char letters[DISCS + 2];
    int length = 0;
    snprintf(letters, sizeof letters, "%c%s", PATHS_GAME[0], discs);
    for (const char *letter = letters; *letter; letter++, length += 4)
        memcpy(names + length, (const char[]){*letter, ':', '\\', 0}, 4);
    names[length] = 0;
    return length;
}

bool paths_is_disc(const char *root)
{
    return root[0] && strchr(discs, SDL_toupper((unsigned char)root[0])) != NULL;
}
