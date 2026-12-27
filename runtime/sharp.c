#define COBJMACROS
#include "sharp.h"

#include <initguid.h>
#include <share.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "graphics.h"
#include "log.h"
#include "options.h"
#include "settings.h"
#include "texture_key.h"

#define LEAST 64
#define QUEUE 2048
#define MOST_ENTRIES 100000

DEFINE_GUID(SHARP_ID, 0x2c9e4b71, 0x83f5, 0x4a0e, 0xb1, 0x6d, 0x0f, 0x92, 0x57, 0xc4, 0xe8, 0x3a);

typedef enum { STATE_NEW, STATE_PLAIN, STATE_WAITING, STATE_READY } state_t;

typedef struct {
    IUnknownVtbl *lpVtbl;
    LONG references;
    volatile LONG state;
    UINT width, height;
    D3DFORMAT format;
    const sharp_entry_t *entry;
    IDirect3DTexture9 *sharp;
} mark_t;

static sharp_entry_t *entries;
static uint32_t entry_count;
static IDirect3DDevice9 *owner;
static create_texture_t create_plain;
static CRITICAL_SECTION lock;
static HANDLE wake;
static mark_t *queue[QUEUE];
static unsigned queued, taken, loaded, watched, seen;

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
    if (!left) {
        if (mark->sharp)
            IDirect3DTexture9_Release(mark->sharp);
        free(mark);
    }
    return (ULONG)left;
}

static IUnknownVtbl mark_table = {mark_query, mark_add, mark_release};

static bool read_table(FILE *file)
{
    sharp_header_t header;
    if (fread(&header, sizeof header, 1, file) != 1 || header.magic != SHARP_MAGIC || !header.count || header.count > MOST_ENTRIES)
        return false;
    entries = malloc(header.count * sizeof *entries);
    if (!entries || fread(entries, sizeof *entries, header.count, file) != header.count)
        return false;
    entry_count = header.count;
    return true;
}

static bool fill(FILE *file, const sharp_entry_t *entry, IDirect3DTexture9 *texture)
{
    if (_fseeki64(file, (long long)entry->place, SEEK_SET))
        return false;
    for (UINT level = 0; level < entry->levels; level++) {
        D3DLOCKED_RECT locked;
        UINT rows = max(entry->height >> level, 4) / 4, row = texture_level_size(entry->width, 4, entry->format, level);
        if (FAILED(IDirect3DTexture9_LockRect(texture, level, &locked, NULL, 0)))
            return false;
        bool ok = true;
        for (UINT y = 0; y < rows && ok; y++)
            ok = fread((BYTE *)locked.pBits + y * locked.Pitch, row, 1, file) == 1;
        IDirect3DTexture9_UnlockRect(texture, level);
        if (!ok)
            return false;
    }
    return true;
}

static IDirect3DTexture9 *load(FILE *file, const sharp_entry_t *entry)
{
    IDirect3DTexture9 *copy = NULL, *texture = NULL;
    D3DFORMAT format = (D3DFORMAT)entry->format;
    if (FAILED(create_plain(owner, entry->width, entry->height, entry->levels, 0, format, D3DPOOL_SYSTEMMEM, &copy, NULL)))
        return NULL;
    bool ok = fill(file, entry, copy) &&
              SUCCEEDED(create_plain(owner, entry->width, entry->height, entry->levels, 0, format, D3DPOOL_DEFAULT, &texture, NULL)) &&
              SUCCEEDED(IDirect3DDevice9_UpdateTexture(owner, (IDirect3DBaseTexture9 *)copy, (IDirect3DBaseTexture9 *)texture));
    IDirect3DTexture9_Release(copy);
    if (!ok && texture) {
        IDirect3DTexture9_Release(texture);
        texture = NULL;
    }
    return texture;
}

static DWORD WINAPI work(void *data)
{
    FILE *file = data;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    for (;;) {
        WaitForSingleObject(wake, INFINITE);
        EnterCriticalSection(&lock);
        mark_t *mark = queue[taken++ % QUEUE];
        LeaveCriticalSection(&lock);
        mark->sharp = load(file, mark->entry);
        InterlockedExchange(&mark->state, mark->sharp ? STATE_READY : STATE_PLAIN);
        mark_release((IUnknown *)mark);
        loaded++;
    }
}

bool sharp_available(void)
{
    static bool tried, ok;
    if (tried)
        return ok;
    tried = true;
    FILE *file = options.original || !graphics_has_room() ? NULL : _fsopen(SHARP_FILE, "rb", _SH_DENYNO);
    if (!file)
        return false;
    InitializeCriticalSection(&lock);
    wake = CreateSemaphoreA(NULL, 0, QUEUE, NULL);
    ok = wake && read_table(file) && CreateThread(NULL, 0, work, file, 0, NULL);
    log_line("%u sharp textures there", entry_count);
    return ok;
}

void sharp_watch(IDirect3DDevice9 *device, create_texture_t create, IDirect3DTexture9 *texture, UINT width, UINT height, D3DFORMAT format)
{
    bool packed = format == D3DFMT_DXT1 || format == D3DFMT_DXT3;
    if (!packed || width < LEAST || height < LEAST || !sharp_available())
        return;
    mark_t *mark = calloc(1, sizeof *mark);
    if (!mark)
        return;
    owner = device;
    create_plain = create;
    *mark = (mark_t){.lpVtbl = &mark_table, .references = 1, .width = width, .height = height, .format = format};
    IDirect3DTexture9_SetPrivateData(texture, &SHARP_ID, mark, sizeof(IUnknown *), D3DSPD_IUNKNOWN);
    mark_release((IUnknown *)mark);
    watched++;
}

static void recognise(mark_t *mark, IDirect3DTexture9 *texture)
{
    D3DLOCKED_RECT locked;
    mark->state = STATE_PLAIN;
    if (++seen % 100 == 0 && options.seconds)
        log_line("sharp textures: %u watched, %u looked at, %u found, %u loaded", watched, seen, queued, loaded);
    if (FAILED(IDirect3DTexture9_LockRect(texture, 0, &locked, NULL, D3DLOCK_READONLY)))
        return;
    uint64_t key = texture_key(mark->width, mark->height, mark->format, locked.pBits, (uint32_t)locked.Pitch);
    IDirect3DTexture9_UnlockRect(texture, 0);
    for (uint32_t i = 0; i < entry_count && !mark->entry; i++)
        if (entries[i].key == key)
            mark->entry = &entries[i];
    if (!mark->entry || queued - taken >= QUEUE)
        return;
    mark->state = STATE_WAITING;
    mark_add((IUnknown *)mark);
    EnterCriticalSection(&lock);
    queue[queued++ % QUEUE] = mark;
    LeaveCriticalSection(&lock);
    ReleaseSemaphore(wake, 1, NULL);
}

IDirect3DBaseTexture9 *sharp_instead_of(IDirect3DBaseTexture9 *texture)
{
    mark_t *mark = NULL;
    DWORD size = sizeof mark;
    if (!entry_count || !texture || !settings.sharp || FAILED(IDirect3DBaseTexture9_GetPrivateData(texture, &SHARP_ID, &mark, &size)))
        return texture;
    if (mark->state == STATE_NEW)
        recognise(mark, (IDirect3DTexture9 *)texture);
    IDirect3DBaseTexture9 *instead = mark->state == STATE_READY ? (IDirect3DBaseTexture9 *)mark->sharp : texture;
    IUnknown_Release((IUnknown *)mark);
    return instead;
}
