#include "install.h"

#include <SDL3/SDL.h>
#include <string.h>

#include "log.h"
#include "package.h"
#include "system.h"

#define LIST "installed.txt"
#define FRESH ".new"
#define PATH 1400
#define FILES 2048
#define TRIES 40
#define WAITS 200
#define SPARE (20u << 20)

static plan_t plan;
static SDL_Thread *thread;
static SDL_AtomicInt state, stopped, thousandth;
static word_t error;

static bool say_failed(word_t why)
{
    error = why;
    return false;
}

static void path_of(char *path, const char *folder, const char *name, const char *ending)
{
    SDL_snprintf(path, PATH, "%s/%s%s", folder, name, ending);
}

static bool make_folder_for(const char *path)
{
    char folder[PATH];
    SDL_strlcpy(folder, path, sizeof folder);
    char *end = strrchr(folder, '/');
    if (end)
        *end = 0;
    return SDL_CreateDirectory(folder);
}

static bool write_file(const char *path, const void *data, size_t size)
{
    if (!make_folder_for(path) || !SDL_SaveFile(path, data, size)) {
        log_line("cannot write %s: %s", path, SDL_GetError());
        return false;
    }
    return true;
}

static bool is_ours(const char *name)
{
    return name[0] && name[0] != '/' && !strchr(name, '\\') && !strchr(name, ':') && !strstr(name, "..");
}

static int read_list(const char *folder, char **text, char **names)
{
    char path[PATH];
    int count = 0;
    path_of(path, folder, LIST, "");
    *text = SDL_LoadFile(path, NULL);
    for (char *name = *text ? SDL_strtok_r(*text, "\r\n", &names[FILES]) : NULL; name && count < FILES;
         name = SDL_strtok_r(NULL, "\r\n", &names[FILES]))
        if (is_ours(name))
            names[count++] = name;
    return count;
}

static void remove_empty_folders(const char *folder, char **names, int count)
{
    char path[PATH];
    for (int i = 0; i < count; i++) {
        path_of(path, folder, names[i], "");
        for (char *end = strrchr(path, '/'); end && (size_t)(end - path) > strlen(folder); end = strrchr(path, '/')) {
            *end = 0;
            int found = 0;
            SDL_free(SDL_GlobDirectory(path, NULL, 0, &found));
            if (found || !SDL_RemovePath(path))
                break;
        }
    }
}

static void take_back(const char *folder)
{
    char path[PATH];
    for (int i = 0; i < package_count(); i++) {
        path_of(path, folder, package_entry(i).name, FRESH);
        SDL_RemovePath(path);
    }
}

static bool write_package(void)
{
    char path[PATH];
    uint64_t done = 0, whole = SDL_max(package_size(), 1);
    for (int i = 0; i < package_count(); i++) {
        entry_t entry = package_entry(i);
        if (SDL_GetAtomicInt(&stopped))
            return say_failed(TELL_STOPPED);
        void *data = package_read(i);
        if (!data)
            return say_failed(TELL_BROKEN);
        path_of(path, plan.folder, entry.name, FRESH);
        bool written = write_file(path, data, entry.size);
        SDL_free(data);
        if (!written)
            return say_failed(TELL_NO_WRITING);
        done += entry.size;
        SDL_SetAtomicInt(&thousandth, (int)(done * 950 / whole));
    }
    return true;
}

static bool put_in_place(void)
{
    char from[PATH], to[PATH];
    for (int i = 0; i < package_count(); i++) {
        path_of(from, plan.folder, package_entry(i).name, FRESH);
        path_of(to, plan.folder, package_entry(i).name, "");
        if (!SDL_RenamePath(from, to)) {
            log_line("cannot replace %s: %s", to, SDL_GetError());
            return say_failed(TELL_NO_WRITING);
        }
    }
    return true;
}

static bool is_in_package(const char *name)
{
    for (int i = 0; i < package_count(); i++)
        if (!strcmp(package_entry(i).name, name))
            return true;
    return !strcmp(name, SETUP_PROGRAM);
}

static void remove_old_files(void)
{
    char *text, *names[FILES + 1], path[PATH];
    int count = read_list(plan.folder, &text, names);
    for (int i = 0; i < count; i++) {
        path_of(path, plan.folder, names[i], "");
        if (!is_in_package(names[i]))
            SDL_RemovePath(path);
    }
    remove_empty_folders(plan.folder, names, count);
    SDL_free(text);
}

static bool write_list(void)
{
    char path[PATH];
    path_of(path, plan.folder, LIST, "");
    SDL_IOStream *list = SDL_IOFromFile(path, "wb");
    for (int i = 0; list && i < package_count(); i++)
        SDL_IOprintf(list, "%s\n", package_entry(i).name);
    if (list)
        SDL_IOprintf(list, "%s\n", SETUP_PROGRAM);
    return list && SDL_CloseIO(list);
}

static bool put_in(void)
{
    if (!package_count())
        return say_failed(TELL_NOTHING_INSIDE);
    for (int i = 0; plan.waits && i < WAITS && system_running(plan.folder); i++)
        SDL_Delay(100);
    if (system_running(plan.folder))
        return say_failed(TELL_OPEN_LAUNCHER);
    if (!SDL_CreateDirectory(plan.folder))
        return say_failed(TELL_NO_WRITING);
    if (system_space(plan.folder) < package_size() + SPARE)
        return say_failed(TELL_NO_SPACE);
    if (!write_package() || !put_in_place()) {
        take_back(plan.folder);
        SDL_RemovePath(plan.folder);
        return false;
    }
    remove_old_files();
    if (!write_list() || !system_copy_self(plan.folder, package_start()) ||
        !system_add(plan.folder, plan.desktop, plan.menu, (unsigned)(package_size() / 1024)))
        return say_failed(TELL_NO_WRITING);
    return true;
}

static bool remove_file(const char *path)
{
    for (int i = 0; i < TRIES; i++) {
        if (!SDL_GetPathInfo(path, NULL) || SDL_RemovePath(path))
            return true;
        SDL_Delay(100);
    }
    log_line("cannot remove %s: %s", path, SDL_GetError());
    return false;
}

static bool take_out(void)
{
    char *text, *names[FILES + 1], path[PATH];
    if (system_running(plan.folder))
        return say_failed(TELL_OPEN_LAUNCHER);
    int count = read_list(plan.folder, &text, names);
    bool ok = count > 0;
    for (int i = 0; i < count; i++) {
        path_of(path, plan.folder, names[i], "");
        ok = ok && remove_file(path);
        SDL_SetAtomicInt(&thousandth, (i + 1) * 1000 / count);
    }
    remove_empty_folders(plan.folder, names, count);
    SDL_free(text);
    if (!ok)
        return say_failed(TELL_NO_WRITING);
    path_of(path, plan.folder, LIST, "");
    SDL_RemovePath(path);
    SDL_RemovePath(plan.folder);
    system_forget();
    return true;
}

static int SDLCALL work(void *removing)
{
    bool ok = removing ? take_out() : put_in();
    log_line("%s %s: %s", removing ? "removing" : "installing into", plan.folder, ok ? "ok" : tell(error));
    SDL_SetAtomicInt(&thousandth, ok ? 1000 : 0);
    SDL_SetAtomicInt(&state, ok ? INSTALL_DONE : INSTALL_FAILED);
    return 0;
}

static bool start(const plan_t *wanted, bool removing)
{
    if (install_state() == INSTALL_RUNNING)
        return false;
    install_forget();
    plan = *wanted;
    SDL_SetAtomicInt(&stopped, 0);
    SDL_SetAtomicInt(&thousandth, 0);
    SDL_SetAtomicInt(&state, INSTALL_RUNNING);
    thread = SDL_CreateThread(work, "install", removing ? &plan : NULL);
    if (!thread)
        SDL_SetAtomicInt(&state, INSTALL_FAILED);
    return thread != NULL;
}

bool install_start(const plan_t *wanted)
{
    return start(wanted, false);
}

bool install_remove(const char *folder)
{
    plan_t wanted = {0};
    SDL_strlcpy(wanted.folder, folder, sizeof wanted.folder);
    return start(&wanted, true);
}

void install_stop(void)
{
    SDL_SetAtomicInt(&stopped, 1);
}

install_state_t install_state(void)
{
    return (install_state_t)SDL_GetAtomicInt(&state);
}

float install_part(void)
{
    return (float)SDL_GetAtomicInt(&thousandth) / 1000.0f;
}

word_t install_error(void)
{
    return error;
}

void install_forget(void)
{
    SDL_WaitThread(thread, NULL);
    thread = NULL;
    SDL_SetAtomicInt(&state, INSTALL_IDLE);
}

bool install_is_here(const char *folder)
{
    char path[PATH];
    path_of(path, folder, LIST, "");
    return SDL_GetPathInfo(path, NULL);
}
