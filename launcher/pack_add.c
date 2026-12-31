#include "pack_add.h"

#include <SDL3/SDL.h>
#include <string.h>

#include "archive.h"
#include "downloads.h"
#include "games.h"
#include "log.h"
#include "mods.h"
#include "mod_files.h"
#include "platform.h"
#include "reshade_setup.h"
#include "texture_key.h"
#include "textures.h"

#define PART "pack.part"
#define MOD_PART "mod.part"
#define PATH 1200
#define LARGEST (256u << 20)
#define MOST_NAMES 99
#define CREDIT "credit.txt"
#define TEXMOD ".tpf"
#define SUM_MARK "_0x"

typedef struct {
    char name[96];
    Uint32 sum;
} known_t;

typedef struct {
    char part[PATH], mod_part[PATH];
    archive_t archive;
    known_t *known;
    int count, room, files;
    bool failed, fits;
} job_t;

typedef enum { GOES_NOWHERE, GOES_TO_PACK, GOES_TO_MOD, GOES_WITH_BOTH, GOES_TO_RESHADE } goal_t;

static SDL_Thread *worker;
static SDL_AtomicInt state, stopped, taken, unknown, mod_files, looks, added_to;
static char sources[ADD_FILES][1024], source_path[1024], game_folder[600], pack_name[PACK_NAME];
static int source_count, wanted_game;

static int SDLCALL by_name(const void *a, const void *b)
{
    return SDL_strcasecmp(((const known_t *)a)->name, ((const known_t *)b)->name);
}

static void add_known(void *data, const char *name, Uint32 sum)
{
    job_t *job = data;
    if (job->count == job->room) {
        known_t *more = SDL_realloc(job->known, (size_t)(job->room + 1024) * sizeof *more);
        if (!more)
            return;
        job->known = more;
        job->room += 1024;
    }
    job->known[job->count].sum = sum;
    SDL_strlcpy(job->known[job->count++].name, name, sizeof job->known->name);
}

static bool read_known(job_t *job)
{
    char path[PATH];
    if (!textures_have_names(game_folder) && !textures_write_names(game_folder))
        return false;
    SDL_snprintf(path, sizeof path, "%s/" TEXTURE_NAMES, game_folder);
    char *text = SDL_LoadFile(path, NULL), *rest = NULL;
    for (char *line = text ? SDL_strtok_r(text, "\r\n", &rest) : NULL; line; line = SDL_strtok_r(NULL, "\r\n", &rest)) {
        char *name = strchr(line, ' '), *end = name ? strchr(name, '\t') : NULL;
        if (!end)
            continue;
        *end = 0;
        add_known(job, name + 1, 0);
    }
    SDL_free(text);
    if (job->count)
        SDL_qsort(job->known, (size_t)job->count, sizeof *job->known, by_name);
    return job->count > 0;
}

static const char *own_part(const char *path)
{
    const char *part = path;
    for (const char *c = path; *c; c++)
        if (*c == '/' || *c == '\\')
            part = c + 1;
    return part;
}

static bool is_one_of(const char *ending, const char *const *endings, size_t count)
{
    for (size_t i = 0; i < count; i++)
        if (!SDL_strcasecmp(ending, endings[i]))
            return true;
    return false;
}

static int number_of(const job_t *job, const char *file)
{
    char name[128];
    SDL_snprintf(name, sizeof name, "Data\\%s", file);
    return archive_find(&job->archive, name);
}

static bool in_archive(const job_t *job, const char *file)
{
    return number_of(job, file) >= 0;
}

static bool is_of_the_game(const job_t *job, const char *file, const void *bytes, size_t size)
{
    size_t old_size = 0;
    int number = number_of(job, file);
    void *old = number < 0 ? NULL : archive_read(&job->archive, number, &old_size);
    bool same = old && old_size == size && !memcmp(old, bytes, size);
    SDL_free(old);
    return same;
}

static bool is_texture(const job_t *job, const char *file, const char *ending)
{
    known_t wanted;
    if ((size_t)(ending - file) >= sizeof wanted.name)
        return false;
    SDL_strlcpy(wanted.name, file, (size_t)(ending - file) + 1);
    return SDL_bsearch(&wanted, job->known, (size_t)job->count, sizeof *job->known, by_name) != NULL;
}

static goal_t goal_of(const job_t *job, const char *file)
{
    static const char *const pictures[] = {".dds", ".png", ".jpg", ".jpeg", ".tga", ".bmp"}, *const texts[] = {".txt", ".md"}, *const effects[] = {".ini", ".fx", ".fxh"};
    const char *ending = strrchr(file, '.');
    if (file[0] == '.' || !ending)
        return GOES_NOWHERE;
    if (!SDL_strcasecmp(file, MOD_TEXTS))
        return GOES_TO_MOD;
    if (is_one_of(ending, texts, SDL_arraysize(texts)))
        return GOES_WITH_BOTH;
    if (is_one_of(ending, effects, SDL_arraysize(effects)))
        return GOES_TO_RESHADE;
    if (is_one_of(ending, pictures, SDL_arraysize(pictures)) && is_texture(job, file, ending))
        return GOES_TO_PACK;
    if (mods_knows_kind(file) && (SDL_strcasecmp(ending, ".tga") || in_archive(job, file)))
        return GOES_TO_MOD;
    if (is_one_of(ending, pictures, SDL_arraysize(pictures)))
        SDL_AddAtomicInt(&unknown, 1);
    return GOES_NOWHERE;
}

static bool write_into(const char *folder, const char *file, const void *bytes, size_t size)
{
    char path[PATH];
    SDL_snprintf(path, sizeof path, "%s/%s", folder, file);
    return download_write(path, bytes, size);
}

static bool keep(job_t *job, const char *file, const void *bytes, size_t size)
{
    goal_t goal = goal_of(job, file);
    if (goal == GOES_TO_MOD && is_of_the_game(job, file, bytes, size))
        return true;
    if (goal == GOES_TO_PACK || goal == GOES_WITH_BOTH)
        job->failed |= !write_into(job->part, file, bytes, size);
    if (goal == GOES_TO_MOD || goal == GOES_WITH_BOTH)
        job->failed |= !write_into(job->mod_part, file, bytes, size);
    if (goal == GOES_TO_PACK && !job->failed)
        SDL_AddAtomicInt(&taken, 1);
    if (goal == GOES_TO_RESHADE && reshade_setup_knows(file, bytes, size) && (!HAS_RESHADE || reshade_setup_add(file, bytes, size)))
        SDL_AddAtomicInt(&looks, 1);
    if (goal == GOES_TO_MOD) {
        job->files++;
        job->fits |= !SDL_strcasecmp(file, MOD_TEXTS) || in_archive(job, file);
    }
    return !job->failed;
}

static bool take_packed(void *data, const entry_t *entry, const void *bytes)
{
    return !SDL_GetAtomicInt(&stopped) && keep(data, own_part(entry->name), bytes, entry->size);
}

static bool take_texmod(void *data, const entry_t *entry, const void *bytes)
{
    job_t *job = data;
    char path[PATH];
    const char *file = own_part(entry->name), *mark = strstr(file, SUM_MARK), *ending = strrchr(file, '.');
    if (SDL_GetAtomicInt(&stopped))
        return false;
    if (!mark || !ending)
        return true;
    Uint32 sum = (Uint32)SDL_strtoul(mark + 1, NULL, 16);
    bool found = false;
    for (int i = 0; i < job->count && !job->failed; i++) {
        if (job->known[i].sum != sum)
            continue;
        SDL_snprintf(path, sizeof path, "%s/%s%s", job->part, job->known[i].name, ending);
        if (!found && !SDL_GetPathInfo(path, NULL))
            SDL_AddAtomicInt(&taken, 1);
        found = true;
        job->failed = !download_write(path, bytes, entry->size);
    }
    if (!found)
        SDL_AddAtomicInt(&unknown, 1);
    return !job->failed;
}

static bool take_credit(const job_t *job, const char *note)
{
    char path[PATH];
    size_t length = strlen(note);
    SDL_snprintf(path, sizeof path, "%s/" CREDIT, job->part);
    SDL_IOStream *file = length ? SDL_IOFromFile(path, "ab") : NULL;
    bool ok = !length || (file && SDL_WriteIO(file, note, length) == length && SDL_WriteIO(file, "\n", 1) == 1);
    if (file)
        ok = SDL_CloseIO(file) && ok;
    return ok;
}

static bool is_texmod(const char *path)
{
    const char *ending = strrchr(path, '.');
    return ending && !SDL_strcasecmp(ending, TEXMOD);
}

static bool take_file(job_t *job, const char *path)
{
    size_t size;
    void *bytes = SDL_LoadFile(path, &size);
    bool ok = bytes && keep(job, own_part(path), bytes, size);
    SDL_free(bytes);
    return ok;
}

static bool take_folder(job_t *job)
{
    int count = 0;
    char from[PATH], **found = SDL_GlobDirectory(source_path, NULL, 0, &count);
    bool ok = found != NULL;
    for (int i = 0; ok && i < count && !SDL_GetAtomicInt(&stopped); i++) {
        SDL_PathInfo info;
        SDL_snprintf(from, sizeof from, "%s/%s", source_path, found[i]);
        if (SDL_GetPathInfo(from, &info) && info.type == SDL_PATHTYPE_FILE && info.size && info.size <= LARGEST)
            ok = take_file(job, from);
    }
    SDL_free(found);
    return ok;
}

static bool is_taken(const char *name)
{
    static const char *const folders[] = {TEXTURE_PACKS, MODS_FOLDER};
    char path[PATH];
    for (int i = 0; i < GAMES * 2; i++) {
        const game_t *game = &games[i / 2];
        SDL_snprintf(path, sizeof path, "%s/%s/%s", game->folder, folders[i % 2], name);
        if (game->folder[0] && SDL_GetPathInfo(path, NULL))
            return true;
    }
    return false;
}

static void find_name(void)
{
    char base[PACK_NAME - 4], more[8] = "";
    const char *start = own_part(sources[0]), *ending = strrchr(start, '.');
    SDL_PathInfo info;
    bool file = SDL_GetPathInfo(sources[0], &info) && info.type == SDL_PATHTYPE_FILE;
    size_t length = ending && file ? (size_t)(ending - start) : strlen(start);
    SDL_strlcpy(base, start, SDL_min(length + 1, sizeof base - sizeof more));
    for (char *c = base; *c; c++)
        if (!SDL_isalnum((unsigned char)*c) && !strchr(" -_", *c))
            *c = '_';
    if (!base[0] || base[0] == ' ' || !SDL_strcasecmp(base, "original"))
        SDL_strlcpy(base, "Textures", sizeof base);
    for (size_t end = strlen(base); end && base[end - 1] == ' '; end--)
        base[end - 1] = 0;
    if (source_count > 1)
        SDL_snprintf(more, sizeof more, " + %d", source_count - 1);
    SDL_strlcat(base, more, sizeof base);
    SDL_strlcpy(pack_name, base, sizeof pack_name);
    for (int i = 2; i <= MOST_NAMES + 1; i++) {
        if (!is_taken(pack_name))
            return;
        SDL_snprintf(pack_name, sizeof pack_name, "%s %d", base, i);
    }
}

static bool take_source(job_t *job)
{
    char note[256];
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(source_path, &info))
        return false;
    if (info.type == SDL_PATHTYPE_DIRECTORY)
        return take_folder(job);
    if (is_texmod(source_path))
        return download_unpack_texmod(source_path, note, sizeof note, take_texmod, job) && take_credit(job, note);
    const char *ending = strrchr(source_path, '.');
    return ending && !SDL_strcasecmp(ending, ".zip") ? download_unpack(source_path, take_packed, job) : take_file(job, source_path);
}

static void make_empty(char *path, size_t size, const char *name)
{
    SDL_snprintf(path, size, "%s/%s", game_folder, name);
    if (SDL_GetPathInfo(path, NULL))
        platform_delete_folder(path, true);
}

static bool move_to(const char *part, const char *folder)
{
    char path[PATH];
    SDL_snprintf(path, sizeof path, "%s/%s", game_folder, folder);
    SDL_CreateDirectory(path);
    SDL_snprintf(path, sizeof path, "%s/%s/%s", game_folder, folder, pack_name);
    return SDL_RenamePath(part, path);
}

static add_state_t add(job_t *job, bool sums)
{
    char path[PATH];
    int before = SDL_GetAtomicInt(&taken), looks_before = SDL_GetAtomicInt(&looks);
    make_empty(job->part, sizeof job->part, PART);
    make_empty(job->mod_part, sizeof job->mod_part, MOD_PART);
    SDL_snprintf(path, sizeof path, "%s/data.csa", game_folder);
    if (!archive_open(&job->archive, path) || !(sums ? textures_sums(game_folder, add_known, job) : read_known(job)) || !SDL_CreateDirectory(job->part))
        return ADD_FAILED;
    for (int i = 0; i < source_count; i++) {
        SDL_strlcpy(source_path, sources[i], sizeof source_path);
        if (!take_source(job) || SDL_GetAtomicInt(&stopped))
            return ADD_FAILED;
    }
    bool pack = SDL_GetAtomicInt(&taken) > before, mod = job->files && job->fits;
    if (!pack && !mod)
        return SDL_GetAtomicInt(&looks) > looks_before ? ADD_DONE : ADD_FOREIGN;
    if ((pack && !move_to(job->part, TEXTURE_PACKS)) || (mod && !move_to(job->mod_part, MODS_FOLDER)))
        return ADD_FAILED;
    if (mod)
        SDL_SetAtomicInt(&mod_files, job->files);
    return ADD_DONE;
}

static int SDLCALL work(void *unused)
{
    bool texmod = true, sums = false;
    add_state_t result = ADD_FOREIGN;
    (void)unused;
    for (int i = 0; i < source_count; i++) {
        texmod &= is_texmod(sources[i]);
        sums |= is_texmod(sources[i]);
    }
    find_name();
    for (int i = 0; i < GAMES && result != ADD_FAILED; i++) {
        job_t job = {0};
        int game = (wanted_game + i) % GAMES;
        if (!games[game].folder[0] || games[game].state == GAME_MISSING || (!texmod && result == ADD_DONE))
            continue;
        SDL_strlcpy(game_folder, games[game].folder, sizeof game_folder);
        add_state_t one = add(&job, sums);
        make_empty(job.part, sizeof job.part, PART);
        make_empty(job.mod_part, sizeof job.mod_part, MOD_PART);
        archive_close(&job.archive);
        if (one == ADD_DONE && result != ADD_DONE)
            SDL_SetAtomicInt(&added_to, game);
        if (one != ADD_FOREIGN)
            result = one;
        log_line("adding %s to %s: %s, %d textures, %d unknown pictures so far, %d files, %d looks", pack_name, games[game].id,
                 one == ADD_DONE ? "ok" : one == ADD_FOREIGN ? "nothing fits" : "failed", SDL_GetAtomicInt(&taken), SDL_GetAtomicInt(&unknown), job.files, SDL_GetAtomicInt(&looks));
        SDL_free(job.known);
        if ((one == ADD_DONE && texmod) || (one == ADD_FOREIGN && !texmod && i + 1 < GAMES))
            SDL_SetAtomicInt(&unknown, 0);
    }
    SDL_SetAtomicInt(&state, result);
    return 0;
}

bool pack_add_note(const char *pack, char *note, size_t size)
{
    char path[PATH];
    size_t length = 0;
    SDL_snprintf(path, sizeof path, "%s/" CREDIT, pack);
    char *text = SDL_GetPathInfo(path, NULL) ? SDL_LoadFile(path, &length) : NULL;
    SDL_strlcpy(note, text ? text : "", size);
    note[strcspn(note, "\r\n")] = 0;
    SDL_free(text);
    return *note != 0;
}

bool pack_add_start(const char *const *files, int count, int game)
{
    if (SDL_GetAtomicInt(&state) == ADD_WORKING)
        return false;
    SDL_WaitThread(worker, NULL);
    source_count = SDL_min(count, ADD_FILES);
    wanted_game = game;
    for (int i = 0; i < source_count; i++) {
        SDL_strlcpy(sources[i], files[i], sizeof sources[i]);
        for (size_t end = strlen(sources[i]); end > 1 && strchr("/\\", sources[i][end - 1]); end--)
            sources[i][end - 1] = 0;
    }
    *pack_name = 0;
    SDL_SetAtomicInt(&stopped, 0);
    SDL_SetAtomicInt(&taken, 0);
    SDL_SetAtomicInt(&unknown, 0);
    SDL_SetAtomicInt(&mod_files, 0);
    SDL_SetAtomicInt(&looks, 0);
    SDL_SetAtomicInt(&added_to, game);
    SDL_SetAtomicInt(&state, ADD_WORKING);
    worker = SDL_CreateThread(work, "pack", NULL);
    if (!worker)
        SDL_SetAtomicInt(&state, ADD_FAILED);
    return worker != NULL;
}

add_state_t pack_add_state(add_report_t *report)
{
    add_state_t now = (add_state_t)SDL_GetAtomicInt(&state);
    *report = (add_report_t){SDL_GetAtomicInt(&taken), SDL_GetAtomicInt(&unknown), SDL_GetAtomicInt(&mod_files), SDL_GetAtomicInt(&looks), SDL_GetAtomicInt(&added_to), ""};
    if (now == ADD_DONE)
        SDL_strlcpy(report->name, pack_name, sizeof report->name);
    return now;
}

void pack_add_stop(void)
{
    SDL_SetAtomicInt(&stopped, 1);
    SDL_WaitThread(worker, NULL);
    worker = NULL;
}
