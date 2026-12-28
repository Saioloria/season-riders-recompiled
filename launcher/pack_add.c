#include "pack_add.h"

#include <SDL3/SDL.h>
#include <string.h>

#include "downloads.h"
#include "games.h"
#include "log.h"
#include "platform.h"
#include "texture_key.h"
#include "textures.h"

#define PART "pack.part"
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
    char part[PATH];
    known_t *known;
    int count, room;
    bool failed;
} job_t;

static SDL_Thread *worker;
static SDL_AtomicInt state, stopped, taken, unknown;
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

static bool is_wanted(const job_t *job, const char *file, bool *picture)
{
    static const char *const pictures[] = {".dds", ".png", ".jpg", ".jpeg", ".tga", ".bmp"}, *const texts[] = {".txt", ".md"};
    const char *ending = strrchr(file, '.');
    known_t wanted;
    *picture = false;
    if (file[0] == '.' || !ending)
        return false;
    if (is_one_of(ending, texts, SDL_arraysize(texts)))
        return true;
    if (!is_one_of(ending, pictures, SDL_arraysize(pictures)))
        return false;
    if ((size_t)(ending - file) < sizeof wanted.name) {
        SDL_strlcpy(wanted.name, file, (size_t)(ending - file) + 1);
        *picture = SDL_bsearch(&wanted, job->known, (size_t)job->count, sizeof *job->known, by_name) != NULL;
    }
    if (!*picture)
        SDL_AddAtomicInt(&unknown, 1);
    return *picture;
}

static bool take_packed(void *data, const entry_t *entry, const void *bytes)
{
    job_t *job = data;
    char path[PATH];
    const char *file = own_part(entry->name);
    bool picture;
    if (SDL_GetAtomicInt(&stopped))
        return false;
    if (!is_wanted(job, file, &picture))
        return true;
    SDL_snprintf(path, sizeof path, "%s/%s", job->part, file);
    job->failed = !download_write(path, bytes, entry->size);
    if (picture && !job->failed)
        SDL_AddAtomicInt(&taken, 1);
    return !job->failed;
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

static bool take_folder(job_t *job)
{
    int count = 0;
    char from[PATH], to[PATH], **found = SDL_GlobDirectory(source_path, NULL, 0, &count);
    for (int i = 0; found && i < count && !job->failed && !SDL_GetAtomicInt(&stopped); i++) {
        const char *file = own_part(found[i]);
        SDL_PathInfo info;
        bool picture;
        SDL_snprintf(from, sizeof from, "%s/%s", source_path, found[i]);
        if (!SDL_GetPathInfo(from, &info) || info.type != SDL_PATHTYPE_FILE || info.size > LARGEST || !is_wanted(job, file, &picture))
            continue;
        SDL_snprintf(to, sizeof to, "%s/%s", job->part, file);
        job->failed = !SDL_CopyFile(from, to);
        if (picture && !job->failed)
            SDL_AddAtomicInt(&taken, 1);
    }
    SDL_free(found);
    return found && !job->failed;
}

static bool is_taken(const char *name)
{
    char path[PATH];
    for (int i = 0; i < GAMES; i++) {
        SDL_snprintf(path, sizeof path, "%s/" TEXTURE_PACKS "/%s", games[i].folder, name);
        if (games[i].folder[0] && SDL_GetPathInfo(path, NULL))
            return true;
    }
    return false;
}

static void find_name(void)
{
    char base[PACK_NAME - 4], more[8] = "";
    const char *start = own_part(sources[0]), *ending = strrchr(start, '.');
    size_t length = ending && (!SDL_strcasecmp(ending, ".zip") || !SDL_strcasecmp(ending, TEXMOD)) ? (size_t)(ending - start) : strlen(start);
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
    return download_unpack(source_path, take_packed, job);
}

static add_state_t add(job_t *job, bool sums)
{
    char path[PATH];
    int before = SDL_GetAtomicInt(&taken);
    SDL_snprintf(job->part, sizeof job->part, "%s/" PART, game_folder);
    if (SDL_GetPathInfo(job->part, NULL))
        platform_delete_folder(job->part, true);
    if (!(sums ? textures_sums(game_folder, add_known, job) : read_known(job)) || !SDL_CreateDirectory(job->part))
        return ADD_FAILED;
    for (int i = 0; i < source_count; i++) {
        SDL_strlcpy(source_path, sources[i], sizeof source_path);
        if (!take_source(job) || SDL_GetAtomicInt(&stopped))
            return ADD_FAILED;
    }
    if (SDL_GetAtomicInt(&taken) == before)
        return ADD_FOREIGN;
    SDL_snprintf(path, sizeof path, "%s/" TEXTURE_PACKS, game_folder);
    SDL_CreateDirectory(path);
    SDL_snprintf(path, sizeof path, "%s/" TEXTURE_PACKS "/%s", game_folder, pack_name);
    return SDL_RenamePath(job->part, path) ? ADD_DONE : ADD_FAILED;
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
        if (!games[game].folder[0] || games[game].state == GAME_MISSING || (i && !texmod))
            continue;
        SDL_strlcpy(game_folder, games[game].folder, sizeof game_folder);
        add_state_t one = add(&job, sums);
        if (one != ADD_DONE)
            platform_delete_folder(job.part, true);
        if (one != ADD_FOREIGN)
            result = one;
        log_line("texture pack %s for %s: %s, %d textures, %d unknown pictures so far", pack_name, games[game].id,
                 one == ADD_DONE ? "ok" : one == ADD_FOREIGN ? "nothing fits" : "failed", SDL_GetAtomicInt(&taken), SDL_GetAtomicInt(&unknown));
        SDL_free(job.known);
        if (one == ADD_DONE && texmod)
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
    SDL_SetAtomicInt(&state, ADD_WORKING);
    worker = SDL_CreateThread(work, "pack", NULL);
    if (!worker)
        SDL_SetAtomicInt(&state, ADD_FAILED);
    return worker != NULL;
}

add_state_t pack_add_state(add_report_t *report)
{
    add_state_t now = (add_state_t)SDL_GetAtomicInt(&state);
    *report = (add_report_t){.taken = SDL_GetAtomicInt(&taken), .unknown = SDL_GetAtomicInt(&unknown)};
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
