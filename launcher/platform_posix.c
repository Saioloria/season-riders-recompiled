#include "platform.h"

#include <errno.h>
#ifdef __APPLE__
#include <objc/message.h>
#include <objc/runtime.h>
#endif
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/statvfs.h>

#include "hidden.h"
#include "log.h"

#define PATIENCE "20"
#define SHORT_WAIT 50
#define PATH 1200

bool platform_saves_folder(char *folder, size_t size)
{
    char *own = SDL_GetPrefPath(NULL, "Season Riders Recompiled");
    if (!own)
        return false;
    SDL_strlcpy(folder, own, size);
    SDL_free(own);
    size_t length = strlen(folder);
    if (length > 1 && folder[length - 1] == '/')
        folder[length - 1] = 0;
    return true;
}

bool platform_data_folder(char *folder, size_t size)
{
    if (!platform_saves_folder(folder, size))
        return false;
    char *end = strrchr(folder, '/');
    if (end)
        *end = 0;
    return true;
}

int platform_old_places(char (*places)[512], int most)
{
    const char *home = SDL_getenv("HOME");
    if (!home || !most)
        return 0;
    SDL_strlcpy(places[0], home, sizeof places[0]);
    return 1;
}

bool platform_full_path(const char *from, char *path, size_t size)
{
    char *here = from[0] == '/' ? NULL : SDL_GetCurrentDirectory();
    int length = SDL_snprintf(path, size, "%s%s", here ? here : "", from);
    SDL_free(here);
    return length > 0 && (size_t)length < size;
}

int platform_headless(void)
{
#ifdef __APPLE__
    int code = 1;
    return hidden_start(&code) ? -1 : code;
#else
    return SDL_getenv("DISPLAY") || SDL_getenv("SDL_VIDEO_DRIVER") ? -1 : 1;
#endif
}

bool platform_wants_calm(void)
{
#ifdef __APPLE__
    SEL shared = sel_registerName("sharedWorkspace"), wanted = sel_registerName("accessibilityDisplayShouldReduceMotion");
    id workspace = ((id(*)(id, SEL))objc_msgSend)((id)objc_getClass("NSWorkspace"), shared);
    return workspace && ((BOOL(*)(id, SEL))objc_msgSend)(workspace, wanted);
#else
    return false;
#endif
}

bool platform_has_window(SDL_Process *process)
{
    (void)process;
    return false;
}

void platform_step_back(SDL_Process *process)
{
    Sint64 number = SDL_GetNumberProperty(SDL_GetProcessProperties(process), SDL_PROP_PROCESS_PID_NUMBER, 0);
    if (number)
        setpriority(PRIO_PROCESS, (id_t)number, 19);
}

bool platform_set_time(const char *path, SDL_Time time)
{
    struct timespec times[2] = {{.tv_sec = SDL_NS_TO_SECONDS(time)}, {.tv_sec = SDL_NS_TO_SECONDS(time)}};
    return !utimensat(AT_FDCWD, path, times, 0);
}

bool platform_is_written(const char *path)
{
    static const Uint8 end[] = {'I', 'E', 'N', 'D', 0xAE, 0x42, 0x60, 0x82};
    Uint8 last[sizeof end] = {0};
    SDL_IOStream *file = SDL_IOFromFile(path, "rb");
    bool ok = file && SDL_SeekIO(file, -(Sint64)sizeof end, SDL_IO_SEEK_END) >= 0 && SDL_ReadIO(file, last, sizeof last) == sizeof last && !memcmp(last, end, sizeof end);
    if (file)
        SDL_CloseIO(file);
    return ok;
}

bool platform_make_program(const char *path)
{
    if (!chmod(path, S_IRWXU | S_IRGRP | S_IXGRP | S_IROTH | S_IXOTH))
        return true;
    log_line("%s cannot be made a program: %s", path, strerror(errno));
    return false;
}

bool platform_has_space(const char *folder, Uint64 bytes)
{
    struct statvfs drive;
    return statvfs(folder, &drive) || (Uint64)drive.f_bavail * drive.f_frsize > bytes;
}

static SDL_EnumerationResult SDLCALL remove_entry(void *ok, const char *folder, const char *name)
{
    char path[PATH];
    SDL_PathInfo info;
    SDL_snprintf(path, sizeof path, "%s%s", folder, name);
    if (!SDL_RemovePath(path) && SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_DIRECTORY) {
        SDL_EnumerateDirectory(path, remove_entry, ok);
        *(bool *)ok &= SDL_RemovePath(path);
    }
    return SDL_ENUM_CONTINUE;
}

static bool run(const char *const *arguments, SDL_AtomicInt *stop)
{
    int code = -1;
    SDL_PropertiesID wanted = SDL_CreateProperties();
    SDL_SetPointerProperty(wanted, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)arguments);
    SDL_SetNumberProperty(wanted, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_NULL);
    SDL_Process *process = SDL_CreateProcessWithProperties(wanted);
    SDL_DestroyProperties(wanted);
    if (!process) {
        log_line("%s does not start: %s", arguments[0], SDL_GetError());
        return false;
    }
    while (!SDL_WaitProcess(process, false, &code)) {
        if (stop && SDL_GetAtomicInt(stop))
            SDL_KillProcess(process, true);
        SDL_Delay(SHORT_WAIT);
    }
    SDL_DestroyProcess(process);
    return !code;
}

static bool move_to_trash(const char *folder)
{
#ifdef __APPLE__
    typedef id (*of_text_t)(Class, SEL, const char *);
    typedef id (*of_object_t)(Class, SEL, id);
    typedef id (*plain_t)(Class, SEL);
    typedef BOOL (*trash_t)(id, SEL, id, id *, id *);
    id path = ((of_text_t)objc_msgSend)(objc_getClass("NSString"), sel_registerName("stringWithUTF8String:"), folder);
    id place = path ? ((of_object_t)objc_msgSend)(objc_getClass("NSURL"), sel_registerName("fileURLWithPath:"), path) : NULL;
    id files = ((plain_t)objc_msgSend)(objc_getClass("NSFileManager"), sel_registerName("defaultManager"));
    return place && ((trash_t)objc_msgSend)(files, sel_registerName("trashItemAtURL:resultingItemURL:error:"), place, NULL, NULL);
#else
    const char *const trash[] = {"gio", "trash", folder, NULL};
    return run(trash, NULL);
#endif
}

bool platform_delete_folder(const char *folder, bool for_good)
{
    if (!for_good)
        return move_to_trash(folder);
    bool ok = true;
    SDL_EnumerateDirectory(folder, remove_entry, &ok);
    return SDL_RemovePath(folder) && ok;
}

static SDL_EnumerationResult SDLCALL look_at_drive(void *data, const char *folder, const char *name)
{
    struct {
        drive_t *drives;
        int most, count;
    } *found = data;
    char path[PATH];
    SDL_snprintf(path, sizeof path, "%s%s/data1.cab", folder, name);
    if (found->count == found->most || !SDL_GetPathInfo(path, NULL))
        return SDL_ENUM_CONTINUE;
    drive_t *drive = &found->drives[found->count];
    if (SDL_snprintf(drive->path, sizeof drive->path, "%s%s", folder, name) >= (int)sizeof drive->path)
        return SDL_ENUM_CONTINUE;
    SDL_strlcpy(drive->label, name, sizeof drive->label);
    found->count++;
    return SDL_ENUM_CONTINUE;
}

int platform_drives(drive_t *drives, int most)
{
    struct {
        drive_t *drives;
        int most, count;
    } found = {drives, most, 0};
    char own[PATH];
    const char *user = SDL_getenv("USER");
    const char *const places[] = {"/Volumes/", "/media/", "/mnt/"}, *const with_user[] = {"/media/%s/", "/run/media/%s/"};
    for (size_t i = 0; i < SDL_arraysize(places); i++)
        SDL_EnumerateDirectory(places[i], look_at_drive, &found);
    for (size_t i = 0; user && i < SDL_arraysize(with_user); i++) {
        SDL_snprintf(own, sizeof own, with_user[i], user);
        SDL_EnumerateDirectory(own, look_at_drive, &found);
    }
    return found.count;
}

typedef struct {
    const char *path;
    transfer_t *transfer;
    SDL_AtomicInt done;
} watch_t;

static int SDLCALL watch_size(void *data)
{
    watch_t *watch = data;
    int before = 0;
    SDL_PathInfo info;
    while (!SDL_GetAtomicInt(&watch->done)) {
        if (SDL_GetPathInfo(watch->path, &info)) {
            SDL_AddAtomicInt(&watch->transfer->bytes, (int)info.size - before);
            before = (int)info.size;
        }
        SDL_Delay(SHORT_WAIT);
    }
    if (SDL_GetPathInfo(watch->path, &info))
        SDL_AddAtomicInt(&watch->transfer->bytes, (int)info.size - before);
    return 0;
}

bool platform_fetch(const char *url, const char *path, transfer_t *transfer)
{
    const char *const arguments[] = {"curl", "--fail", "--location", "--silent", "--show-error", "--proto", "=https", "--proto-redir", "=https", "--connect-timeout", PATIENCE,
                                     "--speed-time", PATIENCE, "--speed-limit", "1", "--user-agent", "Mozilla/5.0", "--output", path, "--", url, NULL};
    watch_t watch = {.path = path, .transfer = transfer};
    SDL_RemovePath(path);
    SDL_Thread *thread = SDL_CreateThread(watch_size, "download", &watch);
    bool ok = run(arguments, &transfer->stop);
    SDL_SetAtomicInt(&watch.done, 1);
    SDL_WaitThread(thread, NULL);
    if (!ok && !SDL_GetAtomicInt(&transfer->stop))
        log_line("download: loading failed for %s", url);
    return ok && !SDL_GetAtomicInt(&transfer->stop);
}
