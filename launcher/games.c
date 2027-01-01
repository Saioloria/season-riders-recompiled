#include "games.h"

#include <string.h>

#include "beside.h"
#include "controls.h"
#include "files.h"
#include "log.h"
#include "mod_files.h"
#include "options.h"
#include "platform.h"
#include "preferences.h"
#include "settings.h"
#include "texture_key.h"

#define ARCHIVE "data.csa"
#define EXE "PXStudioEngine.exe"
#define PATCHED_EXE "PXStudioEngine.patched.exe"
#define PLAYER_PROGRAM "season-riders-game" PROGRAM_ENDING
#define CODE_KEY "code.key"
#define APPEARS 6000
#define TEST_SECONDS "6"

game_t games[GAMES] = {
    {.id = "autumn", .name = "Autumn Riders"},
    {.id = "winter", .name = "Winter Riders"},
    {.id = "spring", .name = "Spring Riders"},
    {.id = "summer", .name = "Summer Riders"},
};
const char *const game_languages[GAME_LANGUAGES] = {"en", "de", "sv", "no", "fi", "cs", "hu"};
const char *const game_language_names[GAME_LANGUAGES] = {"English", "Deutsch", "Svenska", "Norsk", "Suomi", "Čeština", "Magyar"};
static const char *const language_files[] = {"Word.pxw", "Help.mht"};

static char root[512], orig[600], code_folder[600], settings_folder[512];
static SDL_Process *running;
static Uint64 running_since;
static SDL_Time started_at;
static bool seen, packed;

static bool exists(const char *format, ...)
{
    char path[1024];
    va_list arguments;
    va_start(arguments, format);
    SDL_vsnprintf(path, sizeof path, format, arguments);
    va_end(arguments);
    return SDL_GetPathInfo(path, NULL);
}

static void find_data(void)
{
    char folder[400], data[512];
    if (!packed) {
        SDL_snprintf(orig, sizeof orig, "%s/orig", root);
        SDL_snprintf(code_folder, sizeof code_folder, "%s/build/code", root);
        return;
    }
    if (options.user[0])
        SDL_snprintf(data, sizeof data, "%s/games", options.user);
    else if (platform_data_folder(folder, sizeof folder))
        SDL_snprintf(data, sizeof data, "%s/Season Riders Recompiled", folder);
    else
        SDL_snprintf(data, sizeof data, "%s/games", settings_folder);
    SDL_CreateDirectory(data);
    SDL_snprintf(orig, sizeof orig, "%s/orig", data);
    SDL_snprintf(code_folder, sizeof code_folder, "%s/gen", data);
    log_line("games in %s", data);
}

bool games_usual_settings(char *folder, size_t size)
{
    char *found = SDL_GetPrefPath(NULL, "Season Riders Recompiled");
    size_t length = found ? strlen(found) : 0;
    if (length > 1)
        SDL_strlcpy(folder, found, SDL_min(size, length));
    SDL_free(found);
    return length > 1;
}

bool games_find_root(const char *asked)
{
    SDL_strlcpy(root, asked[0] ? asked : SDL_GetBasePath(), sizeof root);
    for (char *at = root; *at; at++)
        *at = *at == '\\' ? '/' : *at;
    for (size_t length = strlen(root); length; length = strlen(root)) {
        while (length && (root[length - 1] == '\\' || root[length - 1] == '/'))
            root[--length] = 0;
        if (exists("%s/runtime/code_part.c", root) && exists("%s/config/autumn.json", root))
            break;
        char *cut = asked[0] ? NULL : strrchr(root, '/');
        if (!cut) {
            root[0] = 0;
            break;
        }
        *cut = 0;
    }
    packed = root[0] && (exists("%s/clang", root) || exists("%s/package.txt", root));
    if (options.user[0]) {
        SDL_strlcpy(settings_folder, options.user, sizeof settings_folder);
    } else if (root[0] && !packed) {
        SDL_snprintf(settings_folder, sizeof settings_folder, "%s/build/user", root);
        SDL_strlcpy(options.user, settings_folder, sizeof options.user);
    } else if (packed && beside_start(root)) {
        SDL_strlcpy(settings_folder, options.user, sizeof settings_folder);
    } else if (!games_usual_settings(settings_folder, sizeof settings_folder)) {
        SDL_strlcpy(settings_folder, ".", sizeof settings_folder);
    }
    SDL_CreateDirectory(settings_folder);
    find_data();
    log_line("project folder %s, settings in %s", root[0] ? root : "not found", settings_folder);
    return root[0] != 0;
}

const char *games_root(void)
{
    return root;
}

const char *games_orig(void)
{
    return orig;
}

const char *games_code(void)
{
    return code_folder;
}

bool games_is_packed(void)
{
    return packed;
}

const char *games_settings_folder(void)
{
    return settings_folder;
}

static void read_engine(game_t *game)
{
    char path[1024];
    game->engine[0] = 0;
    SDL_snprintf(path, sizeof path, "%s/config/%s.json", root, game->id);
    char *text = SDL_LoadFile(path, NULL), *entry = text ? strstr(text, "\"engine-") : NULL;
    if (entry)
        SDL_sscanf(entry, "\"engine-%15[0-9-]", game->engine);
    SDL_free(text);
}

static void read_title(game_t *game)
{
    char path[1024];
    game->title[0] = 0;
    SDL_snprintf(path, sizeof path, "%s/init.txt", game->folder);
    char *text = SDL_LoadFile(path, NULL);
    if (text)
        SDL_sscanf(text, " %63[^\r\n]", game->title);
    SDL_free(text);
}

static int SDLCALL compare_saves(const void *a, const void *b)
{
    SDL_Time first = ((const save_t *)a)->time, second = ((const save_t *)b)->time;
    return first < second ? 1 : first > second ? -1 : 0;
}

static void read_saves(game_t *game)
{
    int count = 0;
    char path[1024], folder[512] = "";
    game->save_count = 0;
    if (!options.user[0] && !platform_saves_folder(folder, sizeof folder))
        return;
    SDL_snprintf(game->saves_folder, sizeof game->saves_folder, "%s/%s/SaveGame", options.user[0] ? options.user : folder,
                 game->title);
    char **names = game->title[0] ? SDL_GlobDirectory(game->saves_folder, "*.sav", SDL_GLOB_CASEINSENSITIVE, &count) : NULL;
    for (int i = 0; names && i < count && game->save_count < SAVES; i++) {
        SDL_PathInfo info;
        save_t *save = &game->saves[game->save_count];
        SDL_snprintf(path, sizeof path, "%s/%s", game->saves_folder, names[i]);
        if (strpbrk(names[i], "/\\") || !SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_FILE)
            continue;
        SDL_strlcpy(save->name, names[i], SDL_min(sizeof save->name, strlen(names[i]) - 3));
        save->time = info.modify_time;
        game->save_count++;
    }
    SDL_free(names);
    SDL_qsort(game->saves, (size_t)game->save_count, sizeof game->saves[0], compare_saves);
}

static uint32_t stamp_of(const char *path)
{
    static struct {
        SDL_PathInfo info;
        uint32_t stamp;
    } known;
    SDL_PathInfo now;
    if (!SDL_GetPathInfo(path, &now))
        return 0;
    if (!known.stamp || now.modify_time != known.info.modify_time || now.size != known.info.size) {
        known.info = now;
        known.stamp = files_stamp(path);
    }
    return known.stamp;
}

static bool find_code(game_t *game, const char *exe, const char *suffix)
{
    char path[1024];
    unsigned made_for = 0;
    if (!exists("%s/%s", game->folder, exe))
        return false;
    SDL_snprintf(game->program, sizeof game->program, "%s%s" PLAYER_PROGRAM, packed ? root : SDL_GetBasePath(), packed ? "/" : "");
    SDL_snprintf(game->code, sizeof game->code, "%s/%s%s/" CODE_FILE, code_folder, game->engine, suffix);
    SDL_snprintf(path, sizeof path, "%s/%s%s/" CODE_KEY, code_folder, game->engine, suffix);
    char *text = SDL_LoadFile(path, NULL);
    if (text)
        SDL_sscanf(text, "%x", &made_for);
    SDL_free(text);
    if (!exists("%s", game->program))
        return false;
    game->outdated = !exists("%s", game->code) || !made_for || made_for != stamp_of(game->program);
    return true;
}

void games_refresh(void)
{
    for (int i = 0; i < GAMES; i++) {
        game_t *game = &games[i];
        SDL_snprintf(game->folder, sizeof game->folder, "%s/%s", orig, game->id);
        game->state = GAME_MISSING;
        game->outdated = false;
        game->code[0] = 0;
        read_engine(game);
        read_title(game);
        read_saves(game);
        if (!root[0] || !exists("%s/" ARCHIVE, game->folder))
            continue;
        bool found = game->engine[0] && (find_code(game, PATCHED_EXE, "-patched") || find_code(game, EXE, ""));
        game->state = found && !game->outdated ? GAME_PLAYABLE : GAME_READ;
    }
}

bool games_waits(int number)
{
    return games[number].state == GAME_READ && games[number].outdated && !games[number].tried;
}

int games_find_outdated(void)
{
    for (int i = 0; i < GAMES; i++)
        if (games_waits(i))
            return i;
    return -1;
}

int games_by_id(const char *id)
{
    for (int i = 0; i < GAMES; i++)
        if (!strcmp(games[i].id, id))
            return i;
    return -1;
}

bool games_play(int number, int row)
{
    const game_t *game = &games[number];
    const char *arguments[24];
    char log[1024], size[32], line[16];
    int count = 0, width, height;
    SDL_snprintf(log, sizeof log, "%s/%s.log", settings_folder, game->id);
    preferences_window_size(&width, &height);
    SDL_snprintf(size, sizeof size, "%dx%d", width, height);
    SDL_snprintf(line, sizeof line, "%d", row + 1);
    arguments[count++] = game->program;
    arguments[count++] = "--game";
    arguments[count++] = game->folder;
    if (game->code[0]) {
        arguments[count++] = "--code";
        arguments[count++] = game->code;
    }
    if (options.user[0]) {
        arguments[count++] = "--user";
        arguments[count++] = options.user;
    }
    arguments[count++] = "--log";
    arguments[count++] = log;
    if (preferences.original) {
        arguments[count++] = "--original";
    } else {
        arguments[count++] = "--size";
        arguments[count++] = size;
    }
    if (row == ROW_NEW)
        arguments[count++] = "--new";
    if (row >= 0) {
        arguments[count++] = "--load";
        arguments[count++] = "--row";
        arguments[count++] = line;
    }
    if (options.seconds) {
        arguments[count++] = "--seconds";
        arguments[count++] = TEST_SECONDS;
    }
    arguments[count] = NULL;
    running = SDL_CreateProcess(arguments, false);
    running_since = SDL_GetTicks();
    SDL_GetCurrentTime(&started_at);
    seen = false;
    if (running)
        log_line("started %s, save %d", game->id, row);
    else
        log_line("%s does not start: %s", game->program, SDL_GetError());
    return running != NULL;
}

SDL_Time games_started(void)
{
    return started_at;
}

run_state_t games_running(void)
{
    int code;
    if (!running)
        return RUN_NOTHING;
    if (SDL_WaitProcess(running, false, &code)) {
        SDL_DestroyProcess(running);
        running = NULL;
        log_line("the game has ended with %d", code);
        return code ? RUN_CRASHED : RUN_ENDED;
    }
    if (!seen)
        seen = platform_has_window(running);
    return seen || SDL_GetTicks() - running_since > APPEARS ? RUN_PLAYING : RUN_STARTING;
}

bool games_back_up(int number, int save, char *name, size_t size)
{
    const game_t *game = &games[number];
    char folder[1024], from[1024], to[1024];
    SDL_DateTime date;
    SDL_Time now;
    SDL_GetCurrentTime(&now);
    SDL_TimeToDateTime(now, &date, true);
    SDL_snprintf(name, size, "%s %04d-%02d-%02d %02d.%02d.%02d.sav", game->saves[save].name, date.year, date.month, date.day,
                 date.hour, date.minute, date.second);
    SDL_snprintf(folder, sizeof folder, "%s/Backup", game->saves_folder);
    SDL_snprintf(from, sizeof from, "%s/%s.sav", game->saves_folder, game->saves[save].name);
    SDL_snprintf(to, sizeof to, "%s/%s", folder, name);
    bool ok = SDL_CreateDirectory(folder) && SDL_CopyFile(from, to);
    log_line("backup %s: %s", to, ok ? "ok" : SDL_GetError());
    return ok;
}

static void unloaded_folder(int number, char *path, size_t size)
{
    SDL_snprintf(path, size, "%s/.unloaded/%s", orig, games[number].id);
}

static SDL_EnumerationResult SDLCALL remove_entry(void *unused, const char *folder, const char *name)
{
    char path[1024];
    (void)unused;
    SDL_snprintf(path, sizeof path, "%s%s", folder, name);
    SDL_PathInfo info;
    if (!SDL_RemovePath(path) && SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_DIRECTORY) {
        SDL_EnumerateDirectory(path, remove_entry, NULL);
        SDL_RemovePath(path);
    }
    return SDL_ENUM_CONTINUE;
}

static SDL_EnumerationResult SDLCALL keep_entry(void *data, const char *folder, const char *name)
{
    char from[1024], to[1024];
    SDL_snprintf(from, sizeof from, "%s%s", folder, name);
    SDL_snprintf(to, sizeof to, "%s/%s", (const char *)data, name);
    if (!exists("%s", to))
        log_line("%s is kept: %s", to, SDL_RenamePath(from, to) ? "ok" : SDL_GetError());
    return SDL_ENUM_CONTINUE;
}

static void keep_own_things(int number, const char *unloaded)
{
    static const char *const own[] = {TEXTURE_PACKS, MODS_FOLDER};
    char from[1024], to[1024];
    for (size_t i = 0; i < SDL_arraysize(own); i++) {
        SDL_snprintf(from, sizeof from, "%s/%s", unloaded, own[i]);
        SDL_snprintf(to, sizeof to, "%s/%s", games[number].folder, own[i]);
        if (exists("%s", from) && SDL_CreateDirectory(to))
            SDL_EnumerateDirectory(from, keep_entry, to);
    }
}

void games_forget_unloaded(int number)
{
    char path[1024];
    unloaded_folder(number, path, sizeof path);
    if (!root[0] || !exists("%s", path))
        return;
    if (exists("%s/" ARCHIVE, games[number].folder))
        keep_own_things(number, path);
    SDL_EnumerateDirectory(path, remove_entry, NULL);
    SDL_RemovePath(path);
    log_line("the unloaded copy of %s is gone", games[number].id);
}

bool games_was_unloaded(int number)
{
    char path[1024];
    unloaded_folder(number, path, sizeof path);
    return exists("%s/" ARCHIVE, path);
}

static bool move_game(const char *from, const char *to)
{
    bool ok = SDL_RenamePath(from, to);
    log_line("%s to %s: %s", from, to, ok ? "ok" : SDL_GetError());
    games_refresh();
    return ok;
}

bool games_unload(int number)
{
    char path[1024], parent[1024];
    if (games[number].state == GAME_MISSING)
        return false;
    games_forget_unloaded(number);
    unloaded_folder(number, path, sizeof path);
    SDL_snprintf(parent, sizeof parent, "%s/.unloaded", orig);
    SDL_CreateDirectory(parent);
    return move_game(games[number].folder, path);
}

bool games_put_back(int number)
{
    char path[1024];
    unloaded_folder(number, path, sizeof path);
    return games[number].state == GAME_MISSING && games_was_unloaded(number) && move_game(path, games[number].folder);
}

bool games_has_language(int language)
{
    for (int i = 0; i < GAMES; i++)
        if (games[i].state != GAME_MISSING && exists("%s/languages/%s/Word.pxw", games[i].folder, game_languages[language]))
            return true;
    return false;
}

static bool same_file(const char *first, const char *second)
{
    size_t sizes[2];
    void *a = SDL_LoadFile(first, &sizes[0]), *b = SDL_LoadFile(second, &sizes[1]);
    bool same = a && b && sizes[0] == sizes[1] && !memcmp(a, b, sizes[0]);
    SDL_free(a);
    SDL_free(b);
    return same;
}

int games_language(void)
{
    if (settings.language)
        return settings.language - 1;
    char used[1024], offered[1024];
    for (int i = 0; i < GAMES; i++) {
        if (games[i].state == GAME_MISSING)
            continue;
        SDL_snprintf(used, sizeof used, "%s/Data/Word.pxw", games[i].folder);
        for (int k = 0; k < GAME_LANGUAGES; k++) {
            SDL_snprintf(offered, sizeof offered, "%s/languages/%s/Word.pxw", games[i].folder, game_languages[k]);
            if (same_file(used, offered))
                return k;
        }
    }
    return 0;
}

void games_set_language(int language)
{
    char from[1024], to[1024];
    for (int i = 0; i < GAMES; i++) {
        for (size_t k = 0; k < SDL_arraysize(language_files) && games[i].state != GAME_MISSING; k++) {
            SDL_snprintf(from, sizeof from, "%s/languages/%s/%s", games[i].folder, game_languages[language], language_files[k]);
            SDL_snprintf(to, sizeof to, "%s/Data/%s", games[i].folder, language_files[k]);
            if (exists("%s", from) && !SDL_CopyFile(from, to))
                log_line("language of %s: %s", games[i].id, SDL_GetError());
        }
    }
    settings.language = language + 1;
    controls_save();
    log_line("language of the games: %s", game_languages[language]);
}
