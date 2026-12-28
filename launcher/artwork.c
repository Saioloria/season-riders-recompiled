#include "artwork.h"

#include <string.h>

#include "archive.h"
#include "grid.h"
#include "log.h"
#include "medals.h"
#include "pictures.h"
#include "preferences.h"
#include "sharpen.h"

#define MEDAL_NAME "_Medal_Gold.pte"
#define KEPT "launcher.pictures"
#define KEPT_KIND 0x31505253

typedef enum { STAGE_NOTHING, STAGE_WAITING, STAGE_WORKING, STAGE_FINISHED, STAGE_SHOWN, STAGE_FAILED } stage_t;

typedef struct {
    const char *picture, *map, *medals, *medal;
    bool pale_rim;
} source_t;

typedef struct {
    SDL_Surface *picture, *medal, *map, *medals[MEDALS];
    int medal_count;
} drawn_t;

typedef struct {
    stage_t stage;
    bool dropped, plain;
    char folder[512];
    drawn_t drawn;
} slot_t;

typedef struct {
    Uint32 kind;
    Sint32 sizes[2][2];
    Sint64 archive_size, archive_time;
} kept_t;

artwork_t artworks[GAMES];
texture_t artwork_map;

static const source_t sources[GAMES] = {
    {"Data\\E1_Menu.pte", "Data\\E1_Jorvik_Map.pte", "Data\\L00_", "Data\\L00_027" MEDAL_NAME, true},
    {"Data\\E2_Menu.pte", "Data\\E2_Jorvik_Map.pte", "Data\\E2_", "Data\\E2_Race_10" MEDAL_NAME, false},
    {"Data\\E3_Menu.pte", "Data\\E3_Jorvik_Map.pte", "Data\\E3_", "Data\\E3_Race_03" MEDAL_NAME, false},
    {"Data\\E4_Menu.pte", "Data\\E4_Jorvik_Map.pte", "Data\\E4_", "Data\\E4_Race_02" MEDAL_NAME, true},
};
static slot_t slots[GAMES];
static SDL_Mutex *slots_lock, *files_lock;
static SDL_Thread *worker;
static SDL_AtomicInt worker_ended, stop;
static bool ended;

static void free_drawn(drawn_t *drawn)
{
    SDL_DestroySurface(drawn->picture);
    SDL_DestroySurface(drawn->medal);
    SDL_DestroySurface(drawn->map);
    for (int i = 0; i < drawn->medal_count; i++)
        SDL_DestroySurface(drawn->medals[i]);
    *drawn = (drawn_t){0};
}

bool artwork_start(void)
{
    size_t size;
    void *network = pictures_read(ARTWORK_NETWORK, &size);
    slots_lock = SDL_CreateMutex();
    files_lock = SDL_CreateMutex();
    bool ok = network && sharpen_start(network, size) && slots_lock && files_lock;
    SDL_free(network);
    return ok;
}

static bool is_dropped(int game)
{
    SDL_LockMutex(slots_lock);
    bool dropped = slots[game].dropped || ended;
    SDL_UnlockMutex(slots_lock);
    return dropped;
}

static kept_t describe(const char *archive_path)
{
    SDL_PathInfo info = {0};
    SDL_GetPathInfo(archive_path, &info);
    return (kept_t){.kind = KEPT_KIND, .archive_size = (Sint64)info.size, .archive_time = info.modify_time};
}

static bool move_rows(SDL_IOStream *file, SDL_Surface *surface, bool write)
{
    size_t row = (size_t)surface->w * 4;
    for (int y = 0; y < surface->h; y++) {
        void *at = grid_pixel(surface, 0, y);
        if ((write ? SDL_WriteIO(file, at, row) : SDL_ReadIO(file, at, row)) != row)
            return false;
    }
    return true;
}

static bool read_kept(const char *path, const kept_t *wanted, drawn_t *drawn)
{
    kept_t kept;
    SDL_Surface **const surfaces[2] = {&drawn->picture, &drawn->medal};
    SDL_IOStream *file = SDL_GetPathInfo(path, NULL) ? SDL_IOFromFile(path, "rb") : NULL;
    bool ok = file && SDL_ReadIO(file, &kept, sizeof kept) == sizeof kept && kept.kind == wanted->kind &&
              kept.archive_size == wanted->archive_size && kept.archive_time == wanted->archive_time;
    for (int i = 0; ok && i < 2; i++) {
        ok = kept.sizes[i][0] > 0 && kept.sizes[i][1] > 0 && kept.sizes[i][0] <= 4096 && kept.sizes[i][1] <= 4096;
        *surfaces[i] = ok ? SDL_CreateSurface(kept.sizes[i][0], kept.sizes[i][1], SDL_PIXELFORMAT_ABGR8888) : NULL;
        ok = *surfaces[i] && move_rows(file, *surfaces[i], false);
    }
    if (file)
        SDL_CloseIO(file);
    for (int i = 0; !ok && i < 2; i++) {
        SDL_DestroySurface(*surfaces[i]);
        *surfaces[i] = NULL;
    }
    return ok;
}

static void write_kept(const char *path, kept_t kept, const drawn_t *drawn)
{
    SDL_Surface *const surfaces[2] = {drawn->picture, drawn->medal};
    SDL_IOStream *file = SDL_IOFromFile(path, "wb");
    if (!file) {
        log_line("the launcher sharpens the pictures again next time: %s", SDL_GetError());
        return;
    }
    for (int i = 0; i < 2; i++) {
        kept.sizes[i][0] = surfaces[i]->w;
        kept.sizes[i][1] = surfaces[i]->h;
    }
    bool ok = SDL_WriteIO(file, &kept, sizeof kept) == sizeof kept && move_rows(file, surfaces[0], true) && move_rows(file, surfaces[1], true);
    if (!SDL_CloseIO(file) || !ok)
        SDL_RemovePath(path);
}

static bool is_medal(const char *name, const char *start)
{
    size_t length = strlen(name), ending = strlen(MEDAL_NAME);
    return !SDL_strncasecmp(name, start, strlen(start)) && length > ending && !SDL_strcasecmp(name + length - ending, MEDAL_NAME);
}

static bool read_archive(int game, const char *path, drawn_t *raw)
{
    archive_t archive;
    const source_t *source = &sources[game];
    if (!archive_open(&archive, path))
        return false;
    raw->picture = archive_picture(&archive, archive_find(&archive, source->picture));
    raw->map = archive_picture(&archive, archive_find(&archive, source->map));
    raw->medal = archive_picture(&archive, archive_find(&archive, source->medal));
    for (int i = 0; i < archive.count && raw->medal_count < MEDALS; i++)
        if (is_medal(archive_name(&archive, i), source->medals) && (raw->medals[raw->medal_count] = archive_picture(&archive, i)) != NULL)
            raw->medal_count++;
    archive_close(&archive);
    return raw->picture && raw->medal;
}

static void mark_region(SDL_Surface *map)
{
    int count = map->w * map->h;
    float *golden = SDL_malloc((size_t)count * sizeof *golden);
    for (int i = 0; golden && i < count; i++) {
        const Uint8 *pixel = grid_pixel(map, i % map->w, i / map->w);
        golden[i] = SDL_clamp(((float)pixel[0] - (float)pixel[2] - 25.0f) / 45.0f, 0.0f, 1.0f);
    }
    if (golden)
        grid_blur(golden, map->w, map->h, 4.0f);
    for (int i = 0; golden && i < count; i++)
        grid_pixel(map, i % map->w, i / map->w)[3] = (Uint8)(grid_step(golden[i], 0.45f, 3.3f) * 255.0f);
    SDL_free(golden);
}

static bool wants_plain(void)
{
    return preferences.original || preferences.plain_pictures;
}

static bool draw_pictures(int game, const char *folder, bool plain, drawn_t *drawn)
{
    char archive_path[600], kept_path[600];
    drawn_t raw = {0};
    bool ok = false, kept = false;
    Uint64 since = SDL_GetTicks();
    SDL_snprintf(archive_path, sizeof archive_path, "%s/data.csa", folder);
    SDL_snprintf(kept_path, sizeof kept_path, "%s/" KEPT, folder);
    SDL_LockMutex(files_lock);
    kept_t wanted = describe(archive_path);
    if (!is_dropped(game)) {
        ok = read_archive(game, archive_path, &raw);
        kept = ok && !plain && read_kept(kept_path, &wanted, drawn);
    }
    SDL_UnlockMutex(files_lock);
    if (ok && plain) {
        drawn->picture = raw.picture;
        raw.picture = NULL;
        drawn->medal = medals_clean(raw.medal, sources[game].pale_rim, false, &stop);
        ok = drawn->medal != NULL;
    } else if (ok && !kept) {
        drawn->picture = sharpen(raw.picture, &stop);
        drawn->medal = drawn->picture ? medals_clean(raw.medal, sources[game].pale_rim, true, &stop) : NULL;
        ok = drawn->picture && drawn->medal;
        SDL_LockMutex(files_lock);
        if (ok && !is_dropped(game))
            write_kept(kept_path, wanted, drawn);
        SDL_UnlockMutex(files_lock);
    }
    for (int i = 0; ok && i < raw.medal_count; i++)
        if ((drawn->medals[drawn->medal_count] = medals_clean(raw.medals[i], sources[game].pale_rim, false, &stop)) != NULL)
            drawn->medal_count++;
    if (ok && raw.map) {
        mark_region(raw.map);
        drawn->map = raw.map;
        raw.map = NULL;
    }
    free_drawn(&raw);
    if (ok)
        log_line("pictures of %s after %u ms%s", games[game].id, (unsigned)(SDL_GetTicks() - since), plain ? ", as on the disc" : kept ? ", kept from last time" : "");
    return ok;
}

static int next_game(char *folder, size_t size, bool *plain)
{
    int found = -1;
    SDL_LockMutex(slots_lock);
    for (int i = 0; i < GAMES && found < 0 && !ended; i++) {
        int game = (preferences.game + i) % GAMES;
        if (slots[game].stage == STAGE_WAITING)
            found = game;
    }
    if (found >= 0) {
        slots[found].stage = STAGE_WORKING;
        slots[found].dropped = false;
        SDL_SetAtomicInt(&stop, 0);
        SDL_strlcpy(folder, slots[found].folder, size);
        *plain = slots[found].plain;
    }
    SDL_UnlockMutex(slots_lock);
    return found;
}

static int SDLCALL work_on_pictures(void *unused)
{
    char folder[512];
    bool plain = false;
    (void)unused;
    for (int game; (game = next_game(folder, sizeof folder, &plain)) >= 0;) {
        drawn_t drawn = {0};
        bool ok = draw_pictures(game, folder, plain, &drawn);
        SDL_LockMutex(slots_lock);
        bool wanted = ok && !slots[game].dropped;
        slots[game].stage = slots[game].dropped ? STAGE_NOTHING : ok ? STAGE_FINISHED : STAGE_FAILED;
        slots[game].dropped = false;
        if (wanted) {
            free_drawn(&slots[game].drawn);
            slots[game].drawn = drawn;
        }
        SDL_UnlockMutex(slots_lock);
        if (!wanted)
            free_drawn(&drawn);
    }
    SDL_SetAtomicInt(&worker_ended, 1);
    return 0;
}

static void draw_map(void)
{
    SDL_Surface *whole = NULL;
    for (int i = 0; i < GAMES; i++) {
        SDL_Surface *map = slots[i].stage == STAGE_SHOWN ? slots[i].drawn.map : NULL;
        if (!map)
            continue;
        bool first = !whole;
        if (first)
            whole = SDL_CreateSurface(map->w, map->h, SDL_PIXELFORMAT_ABGR8888);
        for (int y = 0; whole && y < SDL_min(map->h, whole->h); y++) {
            for (int x = 0; x < SDL_min(map->w, whole->w); x++) {
                const Uint8 *from = grid_pixel(map, x, y);
                Uint8 *to = grid_pixel(whole, x, y);
                int amount = first ? 255 : from[3];
                for (int c = 0; c < 3; c++)
                    to[c] = (Uint8)((to[c] * (255 - amount) + from[c] * amount) / 255);
                to[3] = 255;
            }
        }
    }
    if (whole)
        gl_upload(&artwork_map, whole, false);
    else
        gl_forget(&artwork_map);
    SDL_DestroySurface(whole);
}

static void forget(int game)
{
    artwork_t *art = &artworks[game];
    gl_forget(&art->picture);
    gl_forget(&art->medal);
    for (int i = 0; i < art->medal_count; i++)
        gl_forget(&art->medals[i]);
    *art = (artwork_t){0};
    free_drawn(&slots[game].drawn);
}

static void upload(int game)
{
    artwork_t *art = &artworks[game];
    drawn_t *drawn = &slots[game].drawn;
    gl_upload(&art->picture, drawn->picture, false);
    art->tip = medals_tip(drawn->medal);
    gl_upload(&art->medal, drawn->medal, true);
    for (int i = drawn->medal_count; i < art->medal_count; i++)
        gl_forget(&art->medals[i]);
    art->medal_count = drawn->medal_count;
    for (int i = 0; i < drawn->medal_count; i++) {
        gl_upload(&art->medals[i], drawn->medals[i], true);
        SDL_DestroySurface(drawn->medals[i]);
        drawn->medals[i] = NULL;
    }
    SDL_DestroySurface(drawn->picture);
    SDL_DestroySurface(drawn->medal);
    drawn->picture = drawn->medal = NULL;
    drawn->medal_count = 0;
    art->shown = true;
}

void artwork_update(void)
{
    bool waiting = false, changed = false, uploaded = false;
    SDL_LockMutex(slots_lock);
    for (int i = 0; i < GAMES; i++) {
        slot_t *slot = &slots[i];
        bool here = games[i].state != GAME_MISSING;
        if (!here && slot->stage == STAGE_WORKING) {
            slot->dropped = true;
            SDL_SetAtomicInt(&stop, 1);
        } else if (!here && slot->stage != STAGE_NOTHING) {
            changed |= slot->stage == STAGE_SHOWN;
            slot->stage = STAGE_NOTHING;
            forget(i);
        } else if (here && (slot->stage == STAGE_NOTHING || (slot->plain != wants_plain() && (slot->stage == STAGE_SHOWN || slot->stage == STAGE_WAITING || slot->stage == STAGE_FAILED)))) {
            slot->stage = STAGE_WAITING;
            slot->plain = wants_plain();
            SDL_strlcpy(slot->folder, games[i].folder, sizeof slot->folder);
        } else if (slot->stage == STAGE_FINISHED && !uploaded) {
            upload(i);
            slot->stage = STAGE_SHOWN;
            uploaded = changed = true;
        }
        waiting |= slot->stage == STAGE_WAITING;
    }
    if (changed)
        draw_map();
    SDL_UnlockMutex(slots_lock);
    if (worker && SDL_GetAtomicInt(&worker_ended)) {
        SDL_WaitThread(worker, NULL);
        worker = NULL;
    }
    if (waiting && !worker) {
        SDL_SetAtomicInt(&worker_ended, 0);
        worker = SDL_CreateThread(work_on_pictures, "pictures", NULL);
    }
}

void artwork_hold(int game)
{
    SDL_LockMutex(slots_lock);
    if (slots[game].stage == STAGE_WORKING) {
        slots[game].dropped = true;
        SDL_SetAtomicInt(&stop, 1);
    }
    SDL_UnlockMutex(slots_lock);
    SDL_LockMutex(files_lock);
}

void artwork_release(void)
{
    SDL_UnlockMutex(files_lock);
}

void artwork_stop(void)
{
    if (!slots_lock)
        return;
    SDL_LockMutex(slots_lock);
    ended = true;
    SDL_SetAtomicInt(&stop, 1);
    SDL_UnlockMutex(slots_lock);
    if (worker)
        SDL_WaitThread(worker, NULL);
    worker = NULL;
}
