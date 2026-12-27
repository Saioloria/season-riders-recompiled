#define COBJMACROS
#include "shadow.h"

#include <initguid.h>
#include <stdlib.h>
#include <string.h>

#include "vtable.h"

#define KNOWN 8192

DEFINE_GUID(SHADOW_ID, 0x7b5d3c1e, 0x5a61, 0x4d0b, 0x9c, 0x2f, 0x51, 0x0e, 0x6d, 0x33, 0xa8, 0x04);

typedef struct {
    IUnknownVtbl *lpVtbl;
    LONG references;
    IDirect3DVertexBuffer9 *buffer;
    UINT size, first, end;
    bool dynamic;
    BYTE data[];
} shadow_t;

static HRESULT(WINAPI *real_lock)(IDirect3DVertexBuffer9 *, UINT, UINT, void **, DWORD);
static HRESULT(WINAPI *real_unlock)(IDirect3DVertexBuffer9 *);
static shadow_t *volatile known[KNOWN];

static shadow_t *volatile *place_of(const IDirect3DVertexBuffer9 *buffer)
{
    uintptr_t number = (uintptr_t)buffer >> 4;
    return &known[(number ^ number >> 12) % KNOWN];
}

static HRESULT WINAPI shadow_query(IUnknown *self, REFIID id, void **object)
{
    (void)self;
    (void)id;
    *object = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI shadow_add(IUnknown *self)
{
    return (ULONG)InterlockedIncrement(&((shadow_t *)self)->references);
}

static ULONG WINAPI shadow_release(IUnknown *self)
{
    LONG left = InterlockedDecrement(&((shadow_t *)self)->references);
    if (!left) {
        shadow_t *shadow = (shadow_t *)self;
        InterlockedCompareExchangePointer((void *volatile *)place_of(shadow->buffer), NULL, shadow);
        free(shadow);
    }
    return (ULONG)left;
}

static IUnknownVtbl shadow_table = {shadow_query, shadow_add, shadow_release};

static shadow_t *shadow_of(IDirect3DVertexBuffer9 *buffer)
{
    shadow_t *volatile *place = place_of(buffer), *shadow = *place;
    DWORD size = sizeof shadow;
    if (shadow && shadow->buffer == buffer)
        return shadow;
    if (FAILED(IDirect3DVertexBuffer9_GetPrivateData(buffer, &SHADOW_ID, &shadow, &size)))
        return NULL;
    IUnknown_Release((IUnknown *)shadow);
    *place = shadow;
    return shadow;
}

static HRESULT WINAPI lock(IDirect3DVertexBuffer9 *buffer, UINT offset, UINT size, void **data, DWORD flags)
{
    shadow_t *shadow = shadow_of(buffer);
    if (!shadow)
        return real_lock(buffer, offset, size, data, flags);
    if (offset > shadow->size || size > shadow->size - offset)
        return D3DERR_INVALIDCALL;
    UINT end = size ? offset + size : shadow->size;
    if (!(flags & D3DLOCK_READONLY)) {
        shadow->first = min(shadow->first, offset);
        shadow->end = max(shadow->end, end);
    }
    *data = shadow->data + offset;
    return D3D_OK;
}

static HRESULT WINAPI unlock(IDirect3DVertexBuffer9 *buffer)
{
    shadow_t *shadow = shadow_of(buffer);
    void *data;
    if (!shadow)
        return real_unlock(buffer);
    if (shadow->first >= shadow->end)
        return D3D_OK;
    UINT first = shadow->first, size = shadow->end - shadow->first;
    bool whole = shadow->dynamic && size >= shadow->size / 2;
    if (whole) {
        first = 0;
        size = shadow->size;
    }
    HRESULT result = real_lock(buffer, first, size, &data, whole ? D3DLOCK_DISCARD : 0);
    if (SUCCEEDED(result)) {
        memcpy(data, shadow->data + first, size);
        result = real_unlock(buffer);
    }
    shadow->first = shadow->size;
    shadow->end = 0;
    return result;
}

void shadow_attach(IDirect3DVertexBuffer9 *buffer, UINT size, bool dynamic)
{
    shadow_t *shadow = calloc(1, sizeof *shadow + size);
    if (!shadow)
        return;
    shadow->lpVtbl = &shadow_table;
    shadow->references = 1;
    shadow->size = shadow->first = size;
    shadow->buffer = buffer;
    shadow->dynamic = dynamic;
    if (buffer->lpVtbl->Lock != lock) {
        real_lock = buffer->lpVtbl->Lock;
        real_unlock = buffer->lpVtbl->Unlock;
        vtable_replace((void **)&buffer->lpVtbl->Lock, (void *)(ULONG_PTR)lock);
        vtable_replace((void **)&buffer->lpVtbl->Unlock, (void *)(ULONG_PTR)unlock);
    }
    IDirect3DVertexBuffer9_SetPrivateData(buffer, &SHADOW_ID, shadow, sizeof(IUnknown *), D3DSPD_IUNKNOWN);
    IUnknown_Release((IUnknown *)shadow);
}
