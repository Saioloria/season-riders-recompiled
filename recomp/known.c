#include "known.h"

#include <string.h>

#include "files.h"
#include "json.h"
#include "source.h"

#define FULL (100ull << 20)

static const char *const games[KNOWN_GAMES] = {"autumn", "winter", "spring", "summer"};

static SDL_AtomicInt stopped;

void known_stop(void)
{
    SDL_SetAtomicInt(&stopped, 1);
}

bool known_stopped(void)
{
    return SDL_GetAtomicInt(&stopped);
}

bool known_problem(problem_t *problem, const char *reason, const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    SDL_strlcpy(problem->reason, reason, sizeof problem->reason);
    SDL_vsnprintf(problem->detail, sizeof problem->detail, format, arguments);
    va_end(arguments);
    return false;
}

void known_blame_space(problem_t *problem, const char *folder)
{
    if (files_free_space(folder) < FULL)
        SDL_strlcpy(problem->reason, "space", sizeof problem->reason);
}

static bool form_of(const char *config, const char *file, const char *hash, bool *patched)
{
    char *path = files_path("%s/%s", config, file);
    json_t *json = json_read(path);
    const json_t *known = json_find(json, "exe_sha256");
    *patched = !strcmp(json_text(json_find(known, "patched"), ""), hash);
    bool found = *patched || !strcmp(json_text(json_find(known, "cd"), ""), hash);
    json_free(json);
    SDL_free(path);
    return found;
}

bool known_exe(const char *config, const char *path, char *engine, size_t size, bool *patched, problem_t *problem)
{
    char hash[65];
    int count = 0;
    bool found = false;
    if (!files_hash(path, hash))
        return known_problem(problem, "broken", "cannot read %s", files_name(path));
    char **names = SDL_GlobDirectory(config, "engine-*.json", 0, &count);
    for (int i = 0; i < count && !found; i++) {
        found = form_of(config, names[i], hash, patched);
        if (found)
            SDL_strlcpy(engine, names[i] + strlen("engine-"), SDL_min(size, strlen(names[i]) - strlen("engine-.json") + 1));
    }
    SDL_free(names);
    return found || known_problem(problem, "unknown", "unknown " SOURCE_EXE " (sha256 %s). Only the known CD and patched forms are supported", hash);
}

static bool check_form(const char *config, const char *folder, const char *name, bool wanted, known_t *known, bool *there, problem_t *problem)
{
    char engine[16];
    bool patched, ok = true;
    char *path = files_path("%s/%s", folder, name);
    *there = files_exist(path);
    if (*there) {
        ok = known_exe(config, path, engine, sizeof engine, &patched, problem);
        if (ok && patched != wanted)
            ok = known_problem(problem, "unknown", "%s is the %s form", name, patched ? "patched" : "cd");
        if (ok && known->engine[0] && strcmp(known->engine, engine))
            ok = known_problem(problem, "unknown", "the executables belong to different engine builds");
        if (ok)
            SDL_strlcpy(known->engine, engine, sizeof known->engine);
    }
    SDL_free(path);
    return ok;
}

bool known_game(const char *config, const char *folder, known_t *known, problem_t *problem)
{
    char hash[65], engine[32];
    *known = (known_t){0};
    if (!check_form(config, folder, SOURCE_EXE, false, known, &known->cd, problem) || !check_form(config, folder, SOURCE_PATCHED_EXE, true, known, &known->patched, problem))
        return false;
    if (!known->engine[0])
        return known_problem(problem, "nothing", "no " SOURCE_EXE " found");
    char *archive = files_path("%s/" SOURCE_ARCHIVE, folder);
    bool ok = files_hash(archive, hash);
    SDL_free(archive);
    if (!ok)
        return known_problem(problem, "broken", "cannot read " SOURCE_ARCHIVE);
    SDL_snprintf(engine, sizeof engine, "engine-%s", known->engine);
    for (int i = 0; i < KNOWN_GAMES && !known->game[0]; i++) {
        char *path = files_path("%s/%s.json", config, games[i]);
        json_t *json = json_read(path);
        if (!strcmp(json_text(json_find(json, "data_sha256"), ""), hash)) {
            SDL_strlcpy(known->game, games[i], sizeof known->game);
            ok = !strcmp(json_text(json_find(json, "engine"), ""), engine);
        }
        json_free(json);
        SDL_free(path);
    }
    if (!known->game[0])
        return known_problem(problem, "unknown", "unknown " SOURCE_ARCHIVE " (sha256 %s)", hash);
    if (!ok)
        return known_problem(problem, "unknown", "%s belongs to another engine than %s", known->game, engine);
    char *path = files_path("%s/%s.json", config, engine);
    json_t *json = json_read(path);
    known->translatable = json_find(json, "addresses") != NULL;
    json_free(json);
    SDL_free(path);
    return true;
}
