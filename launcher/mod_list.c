#include "mod_list.h"

#include <string.h>

#include "log.h"
#include "mods.h"
#include "platform.h"

typedef struct {
    char *name;
    int mod;
} changed_t;

static mod_t mods[MODS];
static mod_facts_t facts[MODS];
static char folder[MOD_PATH];
static int mod_count, change_count, changes_size, looking_at;
static changed_t *changes;

static void take_file(void *data, const char *name, const char *path, Sint64 size)
{
    (void)data;
    (void)path;
    (void)size;
    bool texts = !SDL_strcasecmp(name, MOD_TEXTS);
    if (!texts && !mods_knows_kind(name))
        return;
    facts[looking_at].files++;
    if (texts || mods[looking_at].state != MOD_ON)
        return;
    if (change_count == changes_size) {
        changed_t *more = SDL_realloc(changes, (size_t)(changes_size + 256) * sizeof *more);
        if (!more)
            return;
        changes = more;
        changes_size += 256;
    }
    changes[change_count++] = (changed_t){SDL_strdup(name), looking_at};
}

static int SDLCALL by_file(const void *a, const void *b)
{
    const changed_t *left = a, *right = b;
    int order = SDL_strcasecmp(left->name, right->name);
    return order ? order : left->mod - right->mod;
}

static void compare(void)
{
    change_count = 0;
    memset(facts, 0, sizeof facts);
    for (looking_at = 0; looking_at < mod_count; looking_at++)
        mods_each_file(folder, mods[looking_at].name, take_file, NULL);
    SDL_qsort(changes, (size_t)change_count, sizeof *changes, by_file);
    for (int i = change_count - 1, last = i; i >= 0; i--) {
        if (SDL_strcasecmp(changes[i].name, changes[last].name))
            last = i;
        mod_facts_t *fact = &facts[changes[i].mod];
        if (changes[i].mod == changes[last].mod)
            continue;
        fact->covered++;
        fact->covered_by = mods[changes[last].mod].name;
    }
    for (int i = 0; i < change_count; i++)
        SDL_free(changes[i].name);
}

const mod_t *mod_list(const char *game, int *count)
{
    char wanted[MOD_PATH];
    SDL_snprintf(wanted, sizeof wanted, "%s/" MODS_FOLDER, game);
    if (strcmp(wanted, folder)) {
        SDL_strlcpy(folder, wanted, sizeof folder);
        mod_count = mods_find(folder, mods);
        compare();
    }
    *count = mod_count;
    return mods;
}

mod_facts_t mod_list_facts(int number)
{
    return facts[number];
}

void mod_list_forget(void)
{
    *folder = 0;
}

static void keep(void)
{
    if (!mods_keep(folder, mods, mod_count))
        log_line("mods: the order in %s cannot be kept", folder);
    compare();
}

void mod_list_switch(int number)
{
    mods[number].state = mods[number].state == MOD_ON ? MOD_OFF : MOD_ON;
    keep();
}

void mod_list_move(int number, int step)
{
    int other = number + step;
    if (other < 0 || other >= mod_count)
        return;
    mod_t moved = mods[number];
    mods[number] = mods[other];
    mods[other] = moved;
    keep();
}

bool mod_list_delete(int number)
{
    char path[MOD_PATH];
    SDL_snprintf(path, sizeof path, "%s/%s", folder, mods[number].name);
    bool gone = platform_delete_folder(path, false);
    log_line("mod %s: %s", path, gone ? "in the recycle bin" : "not deleted");
    mod_list_forget();
    return gone;
}

bool mod_list_blames(const char *game, SDL_Time since)
{
    char path[MOD_PATH];
    SDL_PathInfo info;
    int count;
    SDL_snprintf(path, sizeof path, "%s/" MODS_FOLDER "/" MODS_ORDER, game);
    if (!SDL_GetPathInfo(path, &info) || info.modify_time < since)
        return false;
    mod_list_forget();
    mod_list(game, &count);
    for (int i = 0; i < count; i++)
        if (mods[i].state == MOD_BROKEN)
            return true;
    return false;
}
