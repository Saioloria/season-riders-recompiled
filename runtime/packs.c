#define COBJMACROS
#include "packs.h"

#include <SDL3/SDL.h>
#include <initguid.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "quality.h"
#include "kinds.h"
#include "log.h"
#include "options.h"
#include "settings.h"
#include "texture_file.h"

#pragma warning(push, 0)
#define STBI_NO_STDIO
#include "stb_image.h"
#pragma warning(pop)

#define QUEUE 4096
#define WORKERS 2
#define LARGEST_FILE (256u << 20)

DEFINE_GUID(PACK_ID, 0x2c9e4b71, 0x83f5, 0x4a0e, 0xb1, 0x6d, 0x0f, 0x92, 0x57, 0xc4, 0xe8, 0x3a);

typedef struct {
    uint64_t key;
    char name[88];
} known_t;

typedef struct {
    uint64_t key;
    char path[MAX_PATH];
} picture_t;

typedef struct {
    IUnknownVtbl *lpVtbl;
    LONG references;
    unsigned generation;
    UINT width, height;
    uint32_t format;
    uint64_t key;
    bool has_key, has_kind;
    kind_t kind;
    IDirect3DTexture9 *instead, *fresh;
} mark_t;

typedef struct {
    mark_t *mark;
    unsigned generation;
    char path[MAX_PATH];
} order_t;

static IDirect3DDevice9 *owner;
static create_texture_t create_plain;
static CRITICAL_SECTION lock;
static SDL_Semaphore *wake;
static known_t *known;
static int known_count;
static picture_t *pictures;
static int picture_count, picture_room;
static order_t queue[QUEUE];
static unsigned queued, taken, loaded, watched, generation;
static char borrowed[PACK_NAME];

static HRESULT WINAPI mark_query(IUnknown *self, REFIID id, void **object)
{
    (void)self;
    (void)id;
    *object = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI mark_add(IUnknown *self)
{
    return (ULONG)InterlockedIncrement(&((mark_t *)self)->references);
}

static ULONG WINAPI mark_release(IUnknown *self)
{
    mark_t *mark = (mark_t *)self;
    LONG left = InterlockedDecrement(&mark->references);
    if (left)
        return (ULONG)left;
    if (mark->instead)
        IDirect3DTexture9_Release(mark->instead);
    if (mark->fresh)
        IDirect3DTexture9_Release(mark->fresh);
    free(mark);
    return 0;
}

static IUnknownVtbl mark_table = {mark_query, mark_add, mark_release};

static int by_name(const void *a, const void *b)
{
    return _stricmp(((const known_t *)a)->name, ((const known_t *)b)->name);
}

static int by_key(const void *a, const void *b)
{
    uint64_t left = ((const picture_t *)a)->key, right = ((const picture_t *)b)->key;
    return (left > right) - (left < right);
}

static void read_known(void)
{
    char line[256];
    int room = 0;
    FILE *file = NULL;
    if (known_count || fopen_s(&file, TEXTURE_NAMES, "r") || !file)
        return;
    while (fgets(line, sizeof line, file)) {
        known_t entry = {0};
        unsigned long long key;
        if (sscanf(line, "%llx %87[^\t\r\n]", &key, entry.name) != 2)
            continue;
        entry.key = key;
        if (known_count == room) {
            known_t *more = realloc(known, (size_t)(room += 1024) * sizeof *known);
            if (!more)
                break;
            known = more;
        }
        known[known_count++] = entry;
    }
    fclose(file);
    qsort(known, (size_t)known_count, sizeof *known, by_name);
}

static bool is_picture(const char *name, char *plain)
{
    static const char *const endings[] = {".dds", ".png", ".jpg", ".jpeg", ".tga", ".bmp"};
    const char *end = strrchr(name, '.');
    if (!end || end - name >= (ptrdiff_t)sizeof known->name)
        return false;
    memcpy(plain, name, (size_t)(end - name));
    plain[end - name] = 0;
    for (size_t i = 0; i < ARRAYSIZE(endings); i++)
        if (!_stricmp(end, endings[i]))
            return true;
    return false;
}

static void add_picture(const char *path, const char *name)
{
    known_t wanted = {0};
    strcpy_s(wanted.name, sizeof wanted.name, name);
    const known_t *entry = known ? bsearch(&wanted, known, (size_t)known_count, sizeof *known, by_name) : NULL;
    if (!entry)
        return;
    if (picture_count == picture_room) {
        picture_t *more = realloc(pictures, (size_t)(picture_room + 512) * sizeof *pictures);
        if (!more)
            return;
        pictures = more;
        picture_room += 512;
    }
    pictures[picture_count].key = entry->key;
    strcpy_s(pictures[picture_count++].path, MAX_PATH, path);
}

static void read_folder(const char *folder)
{
    char path[MAX_PATH], name[sizeof known->name];
    int count = 0;
    char **found = SDL_GlobDirectory(folder, NULL, 0, &count);
    for (int i = 0; found && i < count; i++) {
        const char *file = strrchr(found[i], '/') ? strrchr(found[i], '/') + 1 : found[i];
        if (snprintf(path, sizeof path, "%s/%s", folder, found[i]) < (int)sizeof path && file[0] != '.' && is_picture(file, name))
            add_picture(path, name);
    }
    SDL_free(found);
}

static uint8_t *read_file(const char *path, size_t *size)
{
    FILE *file = NULL;
    if (fopen_s(&file, path, "rb") || !file)
        return NULL;
    fseek(file, 0, SEEK_END);
    long length = ftell(file);
    uint8_t *data = length > 0 && (size_t)length < LARGEST_FILE ? malloc((size_t)length) : NULL;
    rewind(file);
    if (data && fread(data, (size_t)length, 1, file) != 1) {
        free(data);
        data = NULL;
    }
    fclose(file);
    *size = data ? (size_t)length : 0;
    return data;
}

static uint8_t *read_picture(const char *path, texture_file_t *texture)
{
    size_t size;
    int width, height;
    uint8_t *file = read_file(path, &size);
    if (!file || texture_file_find(file, size, texture))
        return file;
    uint8_t *pixels = stbi_load_from_memory(file, (int)size, &width, &height, NULL, 4);
    free(file);
    if (!pixels)
        return NULL;
    bool see_through = false;
    for (int i = 0; i < width * height && !see_through; i++)
        see_through = pixels[i * 4 + 3] < 250;
    file = texture_file_make(pixels, (uint32_t)width, (uint32_t)height, see_through, &size);
    free(pixels);
    if (file && !texture_file_find(file, size, texture)) {
        free(file);
        file = NULL;
    }
    return file;
}

static bool fill(const texture_file_t *from, IDirect3DTexture9 *texture)
{
    const uint8_t *data = from->data;
    for (UINT level = 0; level < from->levels; level++) {
        D3DLOCKED_RECT locked;
        UINT size = texture_level_size(from->width, from->height, from->format, level);
        UINT rows = from->format == TEXTURE_RGB ? max(from->height >> level, 1) : (max(from->height >> level, 1) + 3) / 4, row = size / rows;
        if (FAILED(IDirect3DTexture9_LockRect(texture, level, &locked, NULL, 0)))
            return false;
        for (UINT y = 0; y < rows; y++)
            memcpy((BYTE *)locked.pBits + y * locked.Pitch, data + (size_t)y * row, row);
        IDirect3DTexture9_UnlockRect(texture, level);
        data += size;
    }
    return true;
}

static IDirect3DTexture9 *load(const char *path)
{
    IDirect3DTexture9 *copy = NULL, *texture = NULL;
    texture_file_t from;
    uint8_t *file = read_picture(path, &from);
    if (!file) {
        log_line("textures: cannot read %s", path);
        return NULL;
    }
    D3DFORMAT format = (D3DFORMAT)from.format;
    bool ok = SUCCEEDED(create_plain(owner, from.width, from.height, from.levels, 0, format, D3DPOOL_SYSTEMMEM, &copy, NULL)) && fill(&from, copy) &&
              SUCCEEDED(create_plain(owner, from.width, from.height, from.levels, 0, format, D3DPOOL_DEFAULT, &texture, NULL)) &&
              SUCCEEDED(IDirect3DDevice9_UpdateTexture(owner, (IDirect3DBaseTexture9 *)copy, (IDirect3DBaseTexture9 *)texture));
    free(file);
    if (copy)
        IDirect3DTexture9_Release(copy);
    if (!ok && texture) {
        IDirect3DTexture9_Release(texture);
        texture = NULL;
    }
    return texture;
}

static int SDLCALL work(void *data)
{
    (void)data;
    SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_LOW);
    for (;;) {
        SDL_WaitSemaphore(wake);
        EnterCriticalSection(&lock);
        order_t order = queue[taken++ % QUEUE];
        bool late = order.generation != generation;
        LeaveCriticalSection(&lock);
        IDirect3DTexture9 *texture = late ? NULL : load(order.path);
        EnterCriticalSection(&lock);
        if (texture && order.generation == generation) {
            IDirect3DTexture9 *unused = order.mark->fresh;
            order.mark->fresh = texture;
            texture = unused;
        }
        loaded++;
        LeaveCriticalSection(&lock);
        if (texture)
            IDirect3DTexture9_Release(texture);
        mark_release((IUnknown *)order.mark);
    }
}

static bool start(void)
{
    static bool tried, ok;
    if (tried)
        return ok;
    tried = true;
    if (options.original || !quality_wants_packs())
        return false;
    InitializeCriticalSection(&lock);
    wake = SDL_CreateSemaphore(0);
    ok = wake != NULL;
    for (int i = 0; ok && i < WORKERS; i++)
        ok = SDL_CreateThread(work, "textures", NULL) != NULL;
    if (ok)
        packs_reload();
    return ok;
}

void packs_reload(void)
{
    char folder[MAX_PATH];
    if (!start())
        return;
    EnterCriticalSection(&lock);
    picture_count = 0;
    generation++;
    LeaveCriticalSection(&lock);
    read_known();
    if (packs_name()[0]) {
        snprintf(folder, sizeof folder, TEXTURE_PACKS "/%s", packs_name());
        read_folder(folder);
        qsort(pictures, (size_t)picture_count, sizeof *pictures, by_key);
    }
    log_line("textures: %s, %d of %d known ones", packs_name()[0] ? packs_name() : "original", picture_count, known_count);
}

int packs_count(void)
{
    char names[PACKS][PACK_NAME];
    return packs_find(".", names);
}

int packs_textures(void)
{
    return picture_count;
}

unsigned packs_waiting(void)
{
    return queued - loaded;
}

void packs_choose(int step)
{
    char names[PACKS][PACK_NAME];
    int count = packs_find(".", names), now = 0;
    for (int i = 0; i < count; i++)
        if (!_stricmp(names[i], settings.pack))
            now = i + 1;
    now = (now + step + count + 1) % (count + 1);
    strcpy_s(settings.pack, sizeof settings.pack, now ? names[now - 1] : "");
}

void packs_follow_settings(void)
{
    borrowed[0] = 0;
    packs_reload();
}

void packs_turn(int step)
{
    if (!settings.pack[0])
        strcpy_s(settings.pack, sizeof settings.pack, borrowed);
    packs_choose(step);
    packs_follow_settings();
}

const char *packs_first(void)
{
    static char names[PACKS][PACK_NAME];
    return packs_find(".", names) ? names[0] : "";
}

const char *packs_name(void)
{
    return settings.pack[0] ? settings.pack : borrowed;
}

void packs_borrow(void)
{
    char names[PACKS][PACK_NAME];
    if (packs_name()[0] || !start() || !packs_find(".", names))
        return;
    strcpy_s(borrowed, sizeof borrowed, names[0]);
    packs_reload();
}

void packs_watch(IDirect3DDevice9 *device, create_texture_t create, IDirect3DTexture9 *texture, UINT width, UINT height, D3DFORMAT format)
{
    uint32_t kind = format == D3DFMT_X8R8G8B8 ? TEXTURE_RGB : (uint32_t)format;
    if ((kind != TEXTURE_DXT1 && kind != TEXTURE_DXT3 && kind != TEXTURE_RGB) || max(width, height) < TEXTURE_LEAST || options.original)
        return;
    start();
    mark_t *mark = calloc(1, sizeof *mark);
    if (!mark)
        return;
    owner = device;
    create_plain = create;
    *mark = (mark_t){.lpVtbl = &mark_table, .references = 1, .width = width, .height = height, .format = kind};
    IDirect3DTexture9_SetPrivateData(texture, &PACK_ID, mark, sizeof(IUnknown *), D3DSPD_IUNKNOWN);
    mark_release((IUnknown *)mark);
    watched++;
}

static bool read_key(mark_t *mark, IDirect3DTexture9 *texture)
{
    D3DLOCKED_RECT locked;
    if (mark->has_key)
        return true;
    if (FAILED(IDirect3DTexture9_LockRect(texture, 0, &locked, NULL, D3DLOCK_READONLY)))
        return false;
    mark->key = texture_key(mark->width, mark->height, mark->format, locked.pBits, (uint32_t)locked.Pitch);
    IDirect3DTexture9_UnlockRect(texture, 0);
    return mark->has_key = true;
}

static void forget(mark_t *mark)
{
    IDirect3DTexture9 *old = mark->instead;
    mark->instead = NULL;
    if (old)
        IDirect3DTexture9_Release(old);
}

static void look_up(mark_t *mark, IDirect3DTexture9 *texture)
{
    picture_t wanted = {0};
    const picture_t *found = NULL;
    if (picture_count && read_key(mark, texture)) {
        wanted.key = mark->key;
        found = bsearch(&wanted, pictures, (size_t)picture_count, sizeof *pictures, by_key);
    }
    if (found && queued - taken >= QUEUE)
        return;
    mark->generation = generation;
    if (!found) {
        forget(mark);
        return;
    }
    mark_add((IUnknown *)mark);
    EnterCriticalSection(&lock);
    order_t *order = &queue[queued++ % QUEUE];
    order->mark = mark;
    order->generation = generation;
    strcpy_s(order->path, sizeof order->path, found->path);
    LeaveCriticalSection(&lock);
    SDL_SignalSemaphore(wake);
    if (options.seconds && queued % 100 == 0)
        log_line("textures: %u watched, %u found, %u loaded", watched, queued, loaded);
}

static void take_fresh(mark_t *mark)
{
    EnterCriticalSection(&lock);
    IDirect3DTexture9 *fresh = mark->fresh;
    mark->fresh = NULL;
    LeaveCriticalSection(&lock);
    if (!fresh)
        return;
    forget(mark);
    mark->instead = fresh;
}

static kind_t kind_of(uint64_t key)
{
    size_t from = 0, to = SDL_arraysize(known_kinds);
    while (from < to) {
        size_t middle = (from + to) / 2;
        if (known_kinds[middle].key < key)
            from = middle + 1;
        else
            to = middle;
    }
    return from < SDL_arraysize(known_kinds) && known_kinds[from].key == key ? (kind_t)known_kinds[from].kind : KIND_NONE;
}

kind_t packs_kind(IDirect3DBaseTexture9 *texture)
{
    mark_t *mark = NULL;
    DWORD size = sizeof mark;
    if (!texture || FAILED(IDirect3DBaseTexture9_GetPrivateData(texture, &PACK_ID, &mark, &size)))
        return KIND_NONE;
    if (!mark->has_kind && read_key(mark, (IDirect3DTexture9 *)texture)) {
        mark->kind = kind_of(mark->key);
        mark->has_kind = true;
    }
    kind_t kind = mark->kind;
    IUnknown_Release((IUnknown *)mark);
    return kind;
}

IDirect3DBaseTexture9 *packs_instead_of(IDirect3DBaseTexture9 *texture)
{
    mark_t *mark = NULL;
    DWORD size = sizeof mark;
    if (!generation || !texture || !packs_name()[0] || quality_hides_packs() || FAILED(IDirect3DBaseTexture9_GetPrivateData(texture, &PACK_ID, &mark, &size)))
        return texture;
    if (mark->generation != generation)
        look_up(mark, (IDirect3DTexture9 *)texture);
    if (mark->fresh)
        take_fresh(mark);
    IDirect3DBaseTexture9 *instead = mark->instead ? (IDirect3DBaseTexture9 *)mark->instead : texture;
    IUnknown_Release((IUnknown *)mark);
    return instead;
}
