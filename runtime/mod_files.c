#include "mod_files.h"

#include <string.h>

#define DEEPEST 4

typedef struct {
    mod_t *mods;
    int count;
} search_t;

typedef struct {
    mod_file_t take;
    void *data;
    int depth;
} walk_t;

static const char *const kinds[] = {"pte", "pmt", "pso", "wav", "pan", "pme", "psm", "pxo", "pfo", "pco", "tga", "tei", "ter"};
static const char *const states[] = {"off ", "on ", "broken "};

bool mods_knows_kind(const char *name)
{
    const char *ending = strrchr(name, '.');
    for (size_t i = 0; ending && i < SDL_arraysize(kinds); i++)
        if (!SDL_strcasecmp(ending + 1, kinds[i]))
            return true;
    return false;
}

static SDL_EnumerationResult SDLCALL take_folder(void *data, const char *folder, const char *name)
{
    search_t *search = data;
    char path[MOD_PATH];
    SDL_PathInfo info;
    SDL_snprintf(path, sizeof path, "%s%s", folder, name);
    if (name[0] == '.' || strlen(name) >= MOD_NAME || search->count >= MODS || !SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_DIRECTORY)
        return SDL_ENUM_CONTINUE;
    mod_t *mod = &search->mods[search->count++];
    SDL_strlcpy(mod->name, name, sizeof mod->name);
    mod->state = MOD_ON;
    return SDL_ENUM_CONTINUE;
}

static int SDLCALL by_name(const void *a, const void *b)
{
    return SDL_strcasecmp(((const mod_t *)a)->name, ((const mod_t *)b)->name);
}

static int put_forward(mod_t *mods, int count, int done, const char *name, mod_state_t state)
{
    for (int i = done; i < count; i++) {
        if (strcmp(mods[i].name, name))
            continue;
        mod_t found = mods[i];
        memmove(&mods[done + 1], &mods[done], (size_t)(i - done) * sizeof *mods);
        found.state = state;
        mods[done] = found;
        return done + 1;
    }
    return done;
}

int mods_find(const char *folder, mod_t mods[MODS])
{
    char path[MOD_PATH];
    search_t search = {mods, 0};
    SDL_EnumerateDirectory(folder, take_folder, &search);
    SDL_qsort(mods, (size_t)search.count, sizeof *mods, by_name);
    SDL_snprintf(path, sizeof path, "%s/" MODS_ORDER, folder);
    char *text = search.count ? SDL_LoadFile(path, NULL) : NULL, *rest = NULL;
    int done = 0;
    for (char *line = text ? SDL_strtok_r(text, "\r\n", &rest) : NULL; line; line = SDL_strtok_r(NULL, "\r\n", &rest))
        for (size_t i = 0; i < SDL_arraysize(states); i++)
            if (!strncmp(line, states[i], strlen(states[i])))
                done = put_forward(mods, search.count, done, line + strlen(states[i]), (mod_state_t)i);
    SDL_free(text);
    return search.count;
}

bool mods_keep(const char *folder, const mod_t *mods, int count)
{
    char path[MOD_PATH];
    SDL_snprintf(path, sizeof path, "%s/" MODS_ORDER, folder);
    SDL_IOStream *file = SDL_IOFromFile(path, "wb");
    if (!file)
        return false;
    bool written = true;
    for (int i = 0; i < count; i++)
        written &= SDL_IOprintf(file, "%s%s\n", states[mods[i].state], mods[i].name) > 0;
    return SDL_CloseIO(file) && written;
}

static SDL_EnumerationResult SDLCALL take_file(void *data, const char *folder, const char *name)
{
    walk_t *walk = data;
    char path[MOD_PATH];
    SDL_PathInfo info;
    if (name[0] == '.' || SDL_snprintf(path, sizeof path, "%s%s", folder, name) >= (int)sizeof path || !SDL_GetPathInfo(path, &info))
        return SDL_ENUM_CONTINUE;
    if (info.type == SDL_PATHTYPE_FILE)
        walk->take(walk->data, name, path, (Sint64)info.size);
    else if (info.type == SDL_PATHTYPE_DIRECTORY && walk->depth < DEEPEST) {
        walk->depth++;
        SDL_EnumerateDirectory(path, take_file, walk);
        walk->depth--;
    }
    return SDL_ENUM_CONTINUE;
}

void mods_each_file(const char *folder, const char *mod, mod_file_t take, void *data)
{
    char path[MOD_PATH];
    walk_t walk = {take, data, 0};
    SDL_snprintf(path, sizeof path, "%s/%s", folder, mod);
    SDL_EnumerateDirectory(path, take_file, &walk);
}
