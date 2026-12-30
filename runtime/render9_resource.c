#define COBJMACROS
#include "render9_inner.h"

#include <stdlib.h>
#include <string.h>

#include "guest.h"
#include "log.h"

#pragma code_seg(".r9$m")

#define SELF(kind) kind *self = (kind *)raw

static const struct {
    D3DFORMAT format;
    SDL_GPUTextureFormat kind;
    int bytes, block;
} formats[] = {
    {D3DFMT_A8R8G8B8, SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM, 4, 1}, {D3DFMT_X8R8G8B8, SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM, 4, 1},
    {D3DFMT_R5G6B5, SDL_GPU_TEXTUREFORMAT_B5G6R5_UNORM, 2, 1}, {D3DFMT_A1R5G5B5, SDL_GPU_TEXTUREFORMAT_B5G5R5A1_UNORM, 2, 1},
    {D3DFMT_A4R4G4B4, SDL_GPU_TEXTUREFORMAT_B4G4R4A4_UNORM, 2, 1}, {D3DFMT_V8U8, SDL_GPU_TEXTUREFORMAT_R8G8_SNORM, 2, 1},
    {D3DFMT_DXT1, SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM, 8, 4}, {D3DFMT_DXT3, SDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM, 16, 4},
    {D3DFMT_DXT5, SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM, 16, 4}, {D3DFMT_D24S8, SDL_GPU_TEXTUREFORMAT_D24_UNORM_S8_UINT, 4, 1},
    {D3DFMT_D24X8, SDL_GPU_TEXTUREFORMAT_D24_UNORM_S8_UINT, 4, 1}, {D3DFMT_D16, SDL_GPU_TEXTUREFORMAT_D24_UNORM_S8_UINT, 4, 1},
};

static int format_of(D3DFORMAT format)
{
    for (int i = 0; i < (int)SDL_arraysize(formats); i++)
        if (formats[i].format == format)
            return i;
    return -1;
}

SDL_GPUTextureFormat picture_kind(D3DFORMAT format)
{
    int number = format_of(format);
    return number < 0 ? SDL_GPU_TEXTUREFORMAT_INVALID : formats[number].kind;
}

UINT picture_pitch(D3DFORMAT format, UINT width)
{
    int number = format_of(format);
    return (width + (UINT)formats[number].block - 1) / (UINT)formats[number].block * (UINT)formats[number].bytes;
}

UINT picture_rows(D3DFORMAT format, UINT height)
{
    int block = formats[format_of(format)].block;
    return (height + (UINT)block - 1) / (UINT)block;
}

picture_t *picture_create(UINT width, UINT height, UINT levels, DWORD usage, D3DFORMAT format, D3DPOOL pool, UINT samples, bool target, bool depth)
{
    picture_t *picture = calloc(1, sizeof *picture);
    UINT most = 1;
    if (!picture)
        return NULL;
    while (most < LEVELS && (width >> most || height >> most))
        most++;
    *picture = (picture_t){.format = format, .kind = picture_kind(format), .width = width, .height = height, .samples = samples ? samples : 1, .usage = usage, .pool = pool,
                           .count = (int)(!levels || levels > most ? most : levels), .target = target, .depth = depth};
    for (int i = 0; i < picture->count; i++) {
        level_t *level = &picture->levels[i];
        level->width = SDL_max(width >> i, 1);
        level->height = SDL_max(height >> i, 1);
        level->pitch = picture_pitch(format, level->width);
        level->rows = picture_rows(format, level->height);
    }
    return picture;
}

void picture_destroy(picture_t *picture)
{
    LOCKED(render9_forget_picture(picture));
    for (int i = 0; i < picture->count; i++)
        guest_memory_free(picture->levels[i].data);
    free(picture);
}

HRESULT picture_lock(picture_t *picture, UINT number, D3DLOCKED_RECT *locked, const RECT *area, DWORD flags)
{
    level_t *level = &picture->levels[number];
    if (number >= (UINT)picture->count || picture->target || picture->depth)
        return D3DERR_INVALIDCALL;
    if (!level->data)
        level->data = guest_memory((size_t)level->rows * level->pitch);
    if (!level->data)
        return E_OUTOFMEMORY;
    int block = formats[format_of(picture->format)].block, bytes = formats[format_of(picture->format)].bytes;
    level->writing = !(flags & D3DLOCK_READONLY);
    locked->Pitch = (INT)level->pitch;
    locked->pBits = level->data + (area ? (UINT)(area->top / block) * level->pitch + (UINT)(area->left / block * bytes) : 0);
    return D3D_OK;
}

HRESULT picture_unlock(picture_t *picture, UINT number)
{
    if (number >= (UINT)picture->count)
        return D3DERR_INVALIDCALL;
    EnterCriticalSection(&render9_lock);
    if (picture->levels[number].writing) {
        picture->levels[number].dirty = picture->stale = true;
        render9_touched++;
    }
    picture->levels[number].writing = false;
    LeaveCriticalSection(&render9_lock);
    return D3D_OK;
}

static void forget_note(note_t **place)
{
    note_t *note = *place;
    *place = note->next;
    if (note->object) {
        IUnknown *object = *(IUnknown **)note->data;
        IUnknown_Release(object);
    }
    free(note);
}

static note_t **find_note(note_t **notes, REFGUID id)
{
    while (*notes && !IsEqualGUID(&(*notes)->id, id))
        notes = &(*notes)->next;
    return notes;
}

static HRESULT put_note(note_t **notes, REFGUID id, const void *data, DWORD size, DWORD flags)
{
    note_t **old = find_note(notes, id), *note = malloc(sizeof *note + size);
    if (!note)
        return E_OUTOFMEMORY;
    if (*old)
        forget_note(old);
    note->id = *id;
    note->size = size;
    note->object = flags & D3DSPD_IUNKNOWN;
    if (note->object) {
        *(const void **)note->data = data;
        IUnknown_AddRef((IUnknown *)(ULONG_PTR)data);
    } else {
        memcpy(note->data, data, size);
    }
    note->next = *notes;
    *notes = note;
    return D3D_OK;
}

static HRESULT get_note(note_t **notes, REFGUID id, void *data, DWORD *size)
{
    note_t *note = *find_note(notes, id);
    if (!note)
        return D3DERR_NOTFOUND;
    DWORD room = *size;
    *size = note->size;
    if (!data)
        return D3D_OK;
    if (room < note->size)
        return D3DERR_MOREDATA;
    memcpy(data, note->data, note->size);
    if (note->object)
        IUnknown_AddRef(*(IUnknown **)data);
    return D3D_OK;
}

static HRESULT drop_note(note_t **notes, REFGUID id)
{
    note_t **note = find_note(notes, id);
    if (!*note)
        return D3DERR_NOTFOUND;
    forget_note(note);
    return D3D_OK;
}

static HRESULT give_device(device_t *device, IDirect3DDevice9 **given)
{
    *given = (IDirect3DDevice9 *)device;
    InterlockedIncrement(&device->references);
    return D3D_OK;
}

#define QUERY(name, type) \
    static HRESULT STDMETHODCALLTYPE name(type *raw, REFIID id, void **object) \
    { \
        (void)id; \
        *object = raw; \
        IUnknown_AddRef((IUnknown *)raw); \
        return S_OK; \
    }
QUERY(texture_query, IDirect3DTexture9)
QUERY(surface_query, IDirect3DSurface9)
QUERY(buffer_query, IDirect3DVertexBuffer9)
QUERY(shader_query, IDirect3DPixelShader9)
QUERY(block_query, IDirect3DStateBlock9)

static ULONG STDMETHODCALLTYPE texture_add(IDirect3DTexture9 *raw)
{
    return (ULONG)InterlockedIncrement(&((texture_t *)raw)->references);
}

static ULONG STDMETHODCALLTYPE texture_release(IDirect3DTexture9 *raw)
{
    SELF(texture_t);
    LONG left = InterlockedDecrement(&self->references);
    if (left)
        return (ULONG)left;
    while (self->notes)
        forget_note(&self->notes);
    for (int i = 0; i < LEVELS; i++) {
        if (!self->surfaces[i])
            continue;
        while (self->surfaces[i]->notes)
            forget_note(&self->surfaces[i]->notes);
        free(self->surfaces[i]);
    }
    picture_destroy(self->picture);
    free(self);
    return 0;
}

static HRESULT STDMETHODCALLTYPE texture_device(IDirect3DTexture9 *raw, IDirect3DDevice9 **device)
{
    return give_device(((texture_t *)raw)->device, device);
}

static HRESULT STDMETHODCALLTYPE texture_put(IDirect3DTexture9 *raw, REFGUID id, const void *data, DWORD size, DWORD flags)
{
    return put_note(&((texture_t *)raw)->notes, id, data, size, flags);
}

static HRESULT STDMETHODCALLTYPE texture_get(IDirect3DTexture9 *raw, REFGUID id, void *data, DWORD *size)
{
    return get_note(&((texture_t *)raw)->notes, id, data, size);
}

static HRESULT STDMETHODCALLTYPE texture_drop(IDirect3DTexture9 *raw, REFGUID id)
{
    return drop_note(&((texture_t *)raw)->notes, id);
}

static DWORD STDMETHODCALLTYPE texture_priority(IDirect3DTexture9 *raw, DWORD priority)
{
    (void)raw;
    (void)priority;
    return 0;
}

static DWORD STDMETHODCALLTYPE texture_get_priority(IDirect3DTexture9 *raw)
{
    (void)raw;
    return 0;
}

static void STDMETHODCALLTYPE texture_nothing(IDirect3DTexture9 *raw)
{
    (void)raw;
}

static D3DRESOURCETYPE STDMETHODCALLTYPE texture_type(IDirect3DTexture9 *raw)
{
    (void)raw;
    return D3DRTYPE_TEXTURE;
}

static DWORD STDMETHODCALLTYPE texture_levels(IDirect3DTexture9 *raw)
{
    return (DWORD)((texture_t *)raw)->picture->count;
}

static void describe(const picture_t *picture, UINT level, D3DSURFACE_DESC *description)
{
    *description = (D3DSURFACE_DESC){.Format = picture->format, .Type = D3DRTYPE_SURFACE, .Usage = picture->usage, .Pool = picture->pool,
                                     .MultiSampleType = picture->samples > 1 ? (D3DMULTISAMPLE_TYPE)picture->samples : D3DMULTISAMPLE_NONE,
                                     .Width = picture->levels[level].width, .Height = picture->levels[level].height};
}

static HRESULT STDMETHODCALLTYPE texture_describe(IDirect3DTexture9 *raw, UINT level, D3DSURFACE_DESC *description)
{
    SELF(texture_t);
    if (level >= (UINT)self->picture->count)
        return D3DERR_INVALIDCALL;
    describe(self->picture, level, description);
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE texture_surface(IDirect3DTexture9 *raw, UINT level, IDirect3DSurface9 **surface)
{
    SELF(texture_t);
    if (level >= (UINT)self->picture->count)
        return D3DERR_INVALIDCALL;
    if (!self->surfaces[level])
        self->surfaces[level] = surface_create(self->device, self, level, self->picture);
    texture_add(raw);
    *surface = (IDirect3DSurface9 *)self->surfaces[level];
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE texture_lock(IDirect3DTexture9 *raw, UINT level, D3DLOCKED_RECT *locked, const RECT *area, DWORD flags)
{
    return picture_lock(((texture_t *)raw)->picture, level, locked, area, flags);
}

static HRESULT STDMETHODCALLTYPE texture_unlock(IDirect3DTexture9 *raw, UINT level)
{
    return picture_unlock(((texture_t *)raw)->picture, level);
}

static HRESULT STDMETHODCALLTYPE texture_dirty(IDirect3DTexture9 *raw, const RECT *area)
{
    (void)raw;
    (void)area;
    return D3D_OK;
}

texture_t *texture_create(device_t *device, picture_t *picture)
{
    static IDirect3DTexture9Vtbl table;
    if (!table.QueryInterface) {
        render9_fill(&table, sizeof table / sizeof(void *));
        table.AddRef = texture_add;
        table.Release = texture_release;
        table.GetDevice = texture_device;
        table.SetPrivateData = texture_put;
        table.GetPrivateData = texture_get;
        table.FreePrivateData = texture_drop;
        table.SetPriority = texture_priority;
        table.GetPriority = texture_get_priority;
        table.PreLoad = texture_nothing;
        table.GetType = texture_type;
        table.SetLOD = texture_priority;
        table.GetLOD = texture_get_priority;
        table.GetLevelCount = texture_levels;
        table.GenerateMipSubLevels = texture_nothing;
        table.GetLevelDesc = texture_describe;
        table.GetSurfaceLevel = texture_surface;
        table.LockRect = texture_lock;
        table.UnlockRect = texture_unlock;
        table.AddDirtyRect = texture_dirty;
        table.QueryInterface = texture_query;
    }
    texture_t *texture = calloc(1, sizeof *texture);
    if (texture)
        *texture = (texture_t){.table = &table, .references = 1, .device = device, .picture = picture};
    return texture;
}

static ULONG STDMETHODCALLTYPE surface_add(IDirect3DSurface9 *raw)
{
    SELF(surface_t);
    return self->owner ? texture_add((IDirect3DTexture9 *)self->owner) : (ULONG)InterlockedIncrement(&self->references);
}

static ULONG STDMETHODCALLTYPE surface_release(IDirect3DSurface9 *raw)
{
    SELF(surface_t);
    if (self->owner)
        return texture_release((IDirect3DTexture9 *)self->owner);
    LONG left = InterlockedDecrement(&self->references);
    if (left)
        return (ULONG)left;
    while (self->notes)
        forget_note(&self->notes);
    picture_destroy(self->picture);
    free(self);
    return 0;
}

static HRESULT STDMETHODCALLTYPE surface_device(IDirect3DSurface9 *raw, IDirect3DDevice9 **device)
{
    return give_device(((surface_t *)raw)->device, device);
}

static HRESULT STDMETHODCALLTYPE surface_put(IDirect3DSurface9 *raw, REFGUID id, const void *data, DWORD size, DWORD flags)
{
    return put_note(&((surface_t *)raw)->notes, id, data, size, flags);
}

static HRESULT STDMETHODCALLTYPE surface_get(IDirect3DSurface9 *raw, REFGUID id, void *data, DWORD *size)
{
    return get_note(&((surface_t *)raw)->notes, id, data, size);
}

static D3DRESOURCETYPE STDMETHODCALLTYPE surface_type(IDirect3DSurface9 *raw)
{
    (void)raw;
    return D3DRTYPE_SURFACE;
}

static HRESULT STDMETHODCALLTYPE surface_container(IDirect3DSurface9 *raw, REFIID id, void **container)
{
    SELF(surface_t);
    (void)id;
    if (!self->owner)
        return E_NOINTERFACE;
    texture_add((IDirect3DTexture9 *)self->owner);
    *container = self->owner;
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE surface_describe(IDirect3DSurface9 *raw, D3DSURFACE_DESC *description)
{
    SELF(surface_t);
    describe(self->picture, self->level, description);
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE surface_lock(IDirect3DSurface9 *raw, D3DLOCKED_RECT *locked, const RECT *area, DWORD flags)
{
    SELF(surface_t);
    return picture_lock(self->picture, self->level, locked, area, flags);
}

static HRESULT STDMETHODCALLTYPE surface_unlock(IDirect3DSurface9 *raw)
{
    SELF(surface_t);
    return picture_unlock(self->picture, self->level);
}

surface_t *surface_create(device_t *device, texture_t *owner, UINT level, picture_t *picture)
{
    static IDirect3DSurface9Vtbl table;
    if (!table.QueryInterface) {
        render9_fill(&table, sizeof table / sizeof(void *));
        table.AddRef = surface_add;
        table.Release = surface_release;
        table.GetDevice = surface_device;
        table.SetPrivateData = surface_put;
        table.GetPrivateData = surface_get;
        table.GetType = surface_type;
        table.GetContainer = surface_container;
        table.GetDesc = surface_describe;
        table.LockRect = surface_lock;
        table.UnlockRect = surface_unlock;
        table.QueryInterface = surface_query;
    }
    surface_t *surface = calloc(1, sizeof *surface);
    if (surface)
        *surface = (surface_t){.table = &table, .references = 1, .device = device, .owner = owner, .level = level, .picture = picture};
    return surface;
}

static ULONG STDMETHODCALLTYPE buffer_add(IDirect3DVertexBuffer9 *raw)
{
    return (ULONG)InterlockedIncrement(&((buffer_t *)raw)->references);
}

static ULONG STDMETHODCALLTYPE buffer_release(IDirect3DVertexBuffer9 *raw)
{
    SELF(buffer_t);
    LONG left = InterlockedDecrement(&self->references);
    if (left)
        return (ULONG)left;
    while (self->notes)
        forget_note(&self->notes);
    if (self->gpu)
        LOCKED(render9_forget_buffer(self->gpu));
    guest_memory_free(self->data);
    free(self);
    return 0;
}

static HRESULT STDMETHODCALLTYPE buffer_device(IDirect3DVertexBuffer9 *raw, IDirect3DDevice9 **device)
{
    return give_device(((buffer_t *)raw)->device, device);
}

static HRESULT STDMETHODCALLTYPE buffer_put(IDirect3DVertexBuffer9 *raw, REFGUID id, const void *data, DWORD size, DWORD flags)
{
    return put_note(&((buffer_t *)raw)->notes, id, data, size, flags);
}

static HRESULT STDMETHODCALLTYPE buffer_get(IDirect3DVertexBuffer9 *raw, REFGUID id, void *data, DWORD *size)
{
    return get_note(&((buffer_t *)raw)->notes, id, data, size);
}

static DWORD STDMETHODCALLTYPE buffer_priority(IDirect3DVertexBuffer9 *raw, DWORD priority)
{
    (void)raw;
    (void)priority;
    return 0;
}

static void STDMETHODCALLTYPE buffer_preload(IDirect3DVertexBuffer9 *raw)
{
    (void)raw;
}

static D3DRESOURCETYPE STDMETHODCALLTYPE buffer_type(IDirect3DVertexBuffer9 *raw)
{
    return ((buffer_t *)raw)->index ? D3DRTYPE_INDEXBUFFER : D3DRTYPE_VERTEXBUFFER;
}

static HRESULT STDMETHODCALLTYPE buffer_lock(IDirect3DVertexBuffer9 *raw, UINT offset, UINT size, void **data, DWORD flags)
{
    SELF(buffer_t);
    if (offset > self->size || size > self->size - offset)
        return D3DERR_INVALIDCALL;
    if (!(flags & D3DLOCK_READONLY))
        LOCKED(self->first = SDL_min(self->first, offset); self->end = SDL_max(self->end, size ? offset + size : self->size); self->changes++);
    *data = self->data + offset;
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE buffer_unlock(IDirect3DVertexBuffer9 *raw)
{
    (void)raw;
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE buffer_describe(IDirect3DVertexBuffer9 *raw, D3DVERTEXBUFFER_DESC *description)
{
    SELF(buffer_t);
    if (self->index)
        *(D3DINDEXBUFFER_DESC *)description = (D3DINDEXBUFFER_DESC){(D3DFORMAT)self->format, D3DRTYPE_INDEXBUFFER, self->usage, self->pool, self->size};
    else
        *description = (D3DVERTEXBUFFER_DESC){D3DFMT_VERTEXDATA, D3DRTYPE_VERTEXBUFFER, self->usage, self->pool, self->size, self->format};
    return D3D_OK;
}

buffer_t *buffer_create(device_t *device, bool index, UINT size, DWORD usage, DWORD format, D3DPOOL pool)
{
    static IDirect3DVertexBuffer9Vtbl table;
    if (!table.QueryInterface) {
        render9_fill(&table, sizeof table / sizeof(void *));
        table.AddRef = buffer_add;
        table.Release = buffer_release;
        table.GetDevice = buffer_device;
        table.SetPrivateData = buffer_put;
        table.GetPrivateData = buffer_get;
        table.SetPriority = buffer_priority;
        table.PreLoad = buffer_preload;
        table.GetType = buffer_type;
        table.Lock = buffer_lock;
        table.Unlock = buffer_unlock;
        table.GetDesc = buffer_describe;
        table.QueryInterface = buffer_query;
    }
    buffer_t *buffer = calloc(1, sizeof *buffer);
    if (!buffer)
        return NULL;
    *buffer = (buffer_t){.table = &table, .references = 1, .device = device, .index = index, .size = size, .first = size, .usage = usage, .format = format, .pool = pool, .data = guest_memory(size)};
    if (buffer->data)
        return buffer;
    free(buffer);
    return NULL;
}

static ULONG STDMETHODCALLTYPE shader_add(IDirect3DPixelShader9 *raw)
{
    return (ULONG)InterlockedIncrement(&((shader_t *)raw)->references);
}

static ULONG STDMETHODCALLTYPE shader_release(IDirect3DPixelShader9 *raw)
{
    SELF(shader_t);
    LONG left = InterlockedDecrement(&self->references);
    if (!left)
        free(self);
    return (ULONG)left;
}

shader_t *shader_create(device_t *device, const DWORD *code)
{
    static IDirect3DPixelShader9Vtbl table;
    static const struct {
        uint32_t sum;
        int kind;
    } known[] = {{0x3DAE6E87, 1}, {0xE35E5783, 2}, {0x06431CC5, 3}, {0xB7CB349C, 4}};
    uint32_t sum = 0x811C9DC5;
    size_t size = 0;
    while ((code[size / 4] & D3DSI_OPCODE_MASK) != D3DSIO_END || !size)
        size += 4;
    for (size_t i = 0; i < size + 4; i++)
        sum = (sum ^ ((const uint8_t *)code)[i]) * 0x01000193;
    int kind = (code[1] & 0xFFFF0000u) == SHADER_OF_OURS ? (int)(code[1] & 0xFF) : 0;
    for (size_t i = 0; i < SDL_arraysize(known); i++)
        if (known[i].sum == sum)
            kind = known[i].kind;
    if (!kind)
        render9_stop("the pixel shader %08X is not known", (unsigned)sum);
    if (!table.QueryInterface) {
        render9_fill(&table, sizeof table / sizeof(void *));
        table.AddRef = shader_add;
        table.Release = shader_release;
        table.QueryInterface = shader_query;
    }
    shader_t *shader = calloc(1, sizeof *shader);
    if (shader)
        *shader = (shader_t){.table = &table, .references = 1, .device = device, .kind = kind};
    return shader;
}

void state_hold(state_t *state, bool hold)
{
    IUnknown *objects[STAGES + 3] = {(IUnknown *)state->vertices, (IUnknown *)state->indices, (IUnknown *)state->shader};
    for (int i = 0; i < STAGES; i++)
        objects[i + 3] = (IUnknown *)state->textures[i];
    for (int i = 0; i < STAGES + 3; i++) {
        if (objects[i] && hold)
            IUnknown_AddRef(objects[i]);
        else if (objects[i])
            IUnknown_Release(objects[i]);
    }
}

static ULONG STDMETHODCALLTYPE block_add(IDirect3DStateBlock9 *raw)
{
    return (ULONG)InterlockedIncrement(&((block_t *)raw)->references);
}

static ULONG STDMETHODCALLTYPE block_release(IDirect3DStateBlock9 *raw)
{
    SELF(block_t);
    LONG left = InterlockedDecrement(&self->references);
    if (left)
        return (ULONG)left;
    state_hold(&self->state, false);
    if (self->recorded)
        state_hold(&self->before, false);
    free(self);
    return 0;
}

static void take_over(state_t *now, const block_t *block)
{
    const uint32_t *before = (const uint32_t *)&block->before, *after = (const uint32_t *)&block->state;
    for (size_t i = 0; i < sizeof *now / sizeof *before; i++)
        if (before[i] != after[i])
            ((uint32_t *)now)[i] = after[i];
}

static HRESULT STDMETHODCALLTYPE block_capture(IDirect3DStateBlock9 *raw)
{
    SELF(block_t);
    if (self->recorded)
        render9_stop("a recorded block of states is taken again");
    state_t old = self->state;
    self->state = self->device->state;
    state_hold(&self->state, true);
    state_hold(&old, false);
    return D3D_OK;
}

static HRESULT STDMETHODCALLTYPE block_apply(IDirect3DStateBlock9 *raw)
{
    SELF(block_t);
    state_t old;
    EnterCriticalSection(&render9_lock);
    old = self->device->state;
    if (self->recorded)
        take_over(&self->device->state, self);
    else
        self->device->state = self->state;
    self->device->stale = STALE_ALL;
    state_hold(&self->device->state, true);
    LeaveCriticalSection(&render9_lock);
    state_hold(&old, false);
    return D3D_OK;
}

block_t *block_create(device_t *device)
{
    static IDirect3DStateBlock9Vtbl table;
    if (!table.QueryInterface) {
        render9_fill(&table, sizeof table / sizeof(void *));
        table.AddRef = block_add;
        table.Release = block_release;
        table.Capture = block_capture;
        table.Apply = block_apply;
        table.QueryInterface = block_query;
    }
    block_t *block = calloc(1, sizeof *block);
    if (!block)
        return NULL;
    *block = (block_t){.table = &table, .references = 1, .device = device, .state = device->state};
    state_hold(&block->state, true);
    return block;
}
