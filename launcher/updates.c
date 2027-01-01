/* From The Found Expedition by fthomys, https://github.com/fthomys/the-found-expedition
 * License: GPL-3.0-or-later. Changed for this project on 2026-12-27. */
#include "updates.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#include "downloads.h"
#include "games.h"
#include "log.h"
#include "options.h"
#include "preferences.h"
#include "window.h"

#define RELEASES "https://api.github.com/repos/Saioloria/season-riders-recompiled/releases/"
#define FILES "https://github.com/Saioloria/season-riders-recompiled/"
#if defined(_WIN32)
#define ENDING "-windows-x86_64-setup.exe"
#elif defined(__APPLE__) && defined(__aarch64__)
#define ENDING "-macos-arm64.dmg"
#elif defined(__APPLE__)
#define ENDING "-macos-x86_64.dmg"
#else
#define ENDING "-linux-x86_64.AppImage"
#endif
#define SETUP "season-riders-setup.exe"
#define LIST "installed.txt"
#define TEST "SR_UPDATE_TEST"
#define TEST_TIME "40"
#define PATH 1200

static SDL_AtomicInt state;
static SDL_Thread *thread;
static transfer_t transfer;
static channel_t asked;
static offer_t offer;
static bool leaves;

static const char *test_folder(void)
{
    return options.seconds ? SDL_getenv(TEST) : NULL;
}

static bool is_stable(void)
{
    return SR_VERSION[0] == 'v' && !strchr(SR_VERSION, '-');
}

bool updates_packaged(void)
{
    return test_folder() || SR_VERSION[0] == 'v' || !strncmp(SR_VERSION, "nightly-", 8);
}

channel_t updates_channel(void)
{
    if (!updates_packaged())
        return CHANNEL_OFF;
    if (preferences.updates != CHANNEL_AS_PACKAGE)
        return (channel_t)preferences.updates;
    return is_stable() ? CHANNEL_STABLE : CHANNEL_NIGHTLY;
}

static const char *blanks(const char *at)
{
    return at + strspn(at, " \t\r\n");
}

static const char *end_of(const char *at)
{
    int depth = 0;
    do {
        at = blanks(at);
        if (*at == '"') {
            for (at++; *at != '"'; at++) {
                if (*at == '\\')
                    at++;
                if (!*at)
                    return NULL;
            }
            at++;
        } else if (*at == '{' || *at == '[') {
            depth++;
            at++;
        } else if (*at == '}' || *at == ']') {
            depth--;
            at++;
        } else if (*at == ',' || *at == ':') {
            at++;
        } else if (*at) {
            at += strcspn(at, ",:{}[]\" \t\r\n");
        } else {
            return NULL;
        }
    } while (depth > 0);
    return at;
}

static const char *member(const char *object, const char *name)
{
    const size_t length = strlen(name);
    object = object ? blanks(object) : "";
    while (*object == '{' || *object == ',') {
        const char *key = blanks(object + 1), *end = *key == '"' ? end_of(key) : NULL;
        const char *value = end ? blanks(end) : "";
        if (*value != ':')
            return NULL;
        value = blanks(value + 1);
        if ((size_t)(end - key) == length + 2 && !strncmp(key + 1, name, length))
            return value;
        end = end_of(value);
        object = end ? blanks(end) : "";
    }
    return NULL;
}

static bool take_text(const char *value, char *out, size_t size)
{
    const size_t length = value && *value == '"' ? strcspn(value + 1, "\"\\") : 0;
    if (!length || value[1 + length] != '"' || length >= size)
        return false;
    SDL_strlcpy(out, value + 1, length + 1);
    return true;
}

static bool read_file(const char *asset, offer_t *found)
{
    char digest[80];
    const char *size = member(asset, "size");
    if (!take_text(member(asset, "name"), found->name, sizeof found->name) || strlen(found->name) < strlen(ENDING) ||
        strcmp(found->name + strlen(found->name) - strlen(ENDING), ENDING) || strpbrk(found->name, "/\\:"))
        return false;
    if (!take_text(member(asset, "browser_download_url"), found->address, sizeof found->address) || strncmp(found->address, FILES, strlen(FILES)) ||
        !take_text(member(asset, "digest"), digest, sizeof digest) || strncmp(digest, "sha256:", 7) || strlen(digest) != 71 || !size)
        return false;
    SDL_strlcpy(found->sha256, digest + 7, sizeof found->sha256);
    found->size = SDL_atoi(size);
    return found->size > 0;
}

bool updates_read(const char *answer, offer_t *found)
{
    const char *notes = member(answer, "body"), *end = notes ? end_of(notes) : NULL, *mark = NULL, *files = member(answer, "assets");
    char commit[48];
    memset(found, 0, sizeof *found);
    for (const char *at = notes; end && (at = strstr(at, "build sha=")) != NULL && at < end; at++)
        mark = at;
    if (!mark || sscanf(mark, "build sha=%47s time=%lld version=%95s", commit, &found->time, found->version) != 3)
        return false;
    if (!take_text(member(answer, "html_url"), found->page, sizeof found->page) || strncmp(found->page, FILES, strlen(FILES)))
        return false;
    while (files && (*files == '[' || *files == ',')) {
        files = blanks(files + 1);
        if (*files != '{')
            return false;
        if (read_file(files, found))
            return true;
        files = end_of(files);
        files = files ? blanks(files) : NULL;
    }
    return false;
}

static void path_of(char *path, const char *name)
{
    SDL_snprintf(path, PATH, "%s/update/%s", games_settings_folder(), name);
}

static bool fetch(const char *url, const char *name, const char *sha256, int size, const char *path)
{
    char from[PATH];
    const download_t what = {url, sha256, size};
    if (!test_folder())
        return download(&what, path, &transfer);
    SDL_snprintf(from, sizeof from, "%s/%s", test_folder(), name);
    return SDL_CopyFile(from, path) && (!sha256 || download_is_right(&what, path));
}

static int SDLCALL look(void *unused)
{
    char url[200], path[PATH];
    (void)unused;
    SDL_snprintf(url, sizeof url, RELEASES "%s", asked == CHANNEL_NIGHTLY ? "tags/nightly" : "latest");
    path_of(path, "release.json");
    char *answer = fetch(url, "release.json", NULL, 0, path) ? SDL_LoadFile(path, NULL) : NULL;
    SDL_RemovePath(path);
    bool newer = answer && updates_read(answer, &offer) && offer.time > (test_folder() ? 0 : SR_COMMITTED);
    if (!answer)
        log_line("updates: GitHub gives no answer");
    else
        log_line("updates: the channel %s has %s, this is %s", asked == CHANNEL_NIGHTLY ? "nightly" : "stable", offer.version[0] ? offer.version : "nothing", SR_VERSION);
    SDL_free(answer);
    SDL_SetAtomicInt(&state, newer ? UPDATE_OFFERED : UPDATE_NONE);
    return 0;
}

static int SDLCALL load(void *unused)
{
    char path[PATH];
    (void)unused;
    path_of(path, offer.name);
    bool ok = fetch(offer.address, offer.name, offer.sha256, offer.size, path), stopped = SDL_GetAtomicInt(&transfer.stop) != 0;
    log_line("updates: %s %s", offer.version, ok ? "is loaded" : stopped ? "was stopped" : "could not be loaded");
    SDL_SetAtomicInt(&state, ok ? UPDATE_READY : stopped ? UPDATE_OFFERED : UPDATE_FAILED);
    return 0;
}

static void in_background(SDL_ThreadFunction work, update_state_t now)
{
    char folder[PATH];
    SDL_WaitThread(thread, NULL);
    path_of(folder, "");
    SDL_CreateDirectory(folder);
    SDL_SetAtomicInt(&transfer.stop, 0);
    SDL_SetAtomicInt(&transfer.bytes, 0);
    SDL_SetAtomicInt(&state, now);
    thread = SDL_CreateThread(work, "update", NULL);
    if (!thread)
        SDL_SetAtomicInt(&state, UPDATE_NONE);
}

update_state_t updates_state(void)
{
    return (update_state_t)SDL_GetAtomicInt(&state);
}

const offer_t *updates_offer(void)
{
    return &offer;
}

float updates_part(void)
{
    return offer.size ? SDL_min((float)SDL_GetAtomicInt(&transfer.bytes) / (float)offer.size, 1.0f) : 0.0f;
}

static SDL_EnumerationResult SDLCALL remove_one(void *unused, const char *folder, const char *name)
{
    char path[PATH];
    (void)unused;
    SDL_snprintf(path, sizeof path, "%s%s", folder, name);
    SDL_RemovePath(path);
    return SDL_ENUM_CONTINUE;
}

static void tidy(void)
{
    char folder[PATH];
    path_of(folder, "");
    if (SDL_GetPathInfo(folder, NULL)) {
        SDL_EnumerateDirectory(folder, remove_one, NULL);
        folder[strlen(folder) - 1] = 0;
        SDL_RemovePath(folder);
    }
}

void updates_look(void)
{
    updates_close();
    SDL_SetAtomicInt(&state, UPDATE_NONE);
    asked = updates_channel();
    if (asked != CHANNEL_OFF)
        in_background(look, UPDATE_LOOKING);
}

static bool can_replace(char *folder, size_t size)
{
    char path[PATH];
    SDL_strlcpy(folder, SDL_GetBasePath(), size);
    SDL_snprintf(path, sizeof path, "%s" LIST, folder);
    if (folder[0])
        folder[strlen(folder) - 1] = 0;
    return SDL_GetPathInfo(path, NULL);
}

void updates_start(void)
{
    char folder[PATH];
    update_state_t now = updates_state();
    if (now != UPDATE_OFFERED && now != UPDATE_FAILED)
        return;
    if (can_replace(folder, sizeof folder))
        in_background(load, UPDATE_LOADING);
    else if (!window_show_outside(offer.page))
        log_line("updates: %s does not open: %s", offer.page, SDL_GetError());
}

void updates_cancel(void)
{
    SDL_SetAtomicInt(&transfer.stop, 1);
}

bool updates_install(void)
{
    char folder[PATH], path[PATH], log[PATH], user[PATH];
    can_replace(folder, sizeof folder);
    path_of(path, offer.name);
    SDL_snprintf(log, sizeof log, "%s/setup.log", games_settings_folder());
    SDL_snprintf(user, sizeof user, "%s/setup", options.user);
    const char *command[] = {path, "--update", folder, "--log", log, options.seconds ? "--seconds" : NULL, TEST_TIME, "--user", user, NULL};
    SDL_PropertiesID properties = SDL_CreateProperties();
    SDL_SetPointerProperty(properties, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)command);
    SDL_SetBooleanProperty(properties, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, true);
    log_line("updates: %s replaces %s in %s", offer.version, SR_VERSION, folder);
    SDL_Process *process = SDL_CreateProcessWithProperties(properties);
    SDL_DestroyProperties(properties);
    if (!process)
        log_line("updates: the setup does not start: %s", SDL_GetError());
    SDL_SetAtomicInt(&state, process ? UPDATE_NONE : UPDATE_FAILED);
    leaves = process != NULL;
    SDL_DestroyProcess(process);
    return leaves;
}

void updates_close(void)
{
    updates_cancel();
    SDL_WaitThread(thread, NULL);
    thread = NULL;
    if (updates_packaged() && !leaves)
        tidy();
}
