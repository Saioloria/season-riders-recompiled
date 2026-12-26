#define COBJMACROS
#include "sound.h"

#include <initguid.h>
#include <mmreg.h>
#include <dsound.h>
#include <stdlib.h>

#include "log.h"
#include "options.h"
#include "vtable.h"

typedef struct {
    IDirectSoundBuffer8Vtbl *table;
    HRESULT(WINAPI *play)(IDirectSoundBuffer8 *, DWORD, DWORD, DWORD);
    HRESULT(WINAPI *unlock)(IDirectSoundBuffer8 *, void *, DWORD, void *, DWORD);
    HRESULT(WINAPI *query)(IDirectSoundBuffer8 *, REFIID, void **);
} buffer_methods_t;

static HRESULT(WINAPI *real_create_buffer)(IDirectSound8 *, const DSBUFFERDESC *, IDirectSoundBuffer **, IUnknown *);
static buffer_methods_t methods[4];
static volatile LONG buffers, plays, failures, peak;
static volatile LONG64 written;

static buffer_methods_t *methods_of(IDirectSoundBuffer8 *buffer)
{
    for (int i = 0; i < 4; i++)
        if (methods[i].table == buffer->lpVtbl)
            return &methods[i];
    return NULL;
}

static void measure(const void *data, DWORD size)
{
    const short *samples = data;
    LONG highest = 0;
    for (DWORD i = 0; samples && i < size / 2; i++)
        if (abs(samples[i]) > highest)
            highest = abs(samples[i]);
    if (highest > peak)
        InterlockedExchange(&peak, highest);
    InterlockedAdd64(&written, size);
}

static HRESULT WINAPI play(IDirectSoundBuffer8 *buffer, DWORD reserved, DWORD priority, DWORD flags)
{
    HRESULT result = methods_of(buffer)->play(buffer, reserved, priority, flags);
    InterlockedIncrement(FAILED(result) ? &failures : &plays);
    return result;
}

static HRESULT WINAPI unlock(IDirectSoundBuffer8 *buffer, void *first, DWORD first_size, void *second,
                             DWORD second_size)
{
    measure(first, first_size);
    measure(second, second_size);
    return methods_of(buffer)->unlock(buffer, first, first_size, second, second_size);
}

static void watch_buffer(IDirectSoundBuffer8 *buffer);

static HRESULT WINAPI query(IDirectSoundBuffer8 *buffer, REFIID id, void **object)
{
    HRESULT result = methods_of(buffer)->query(buffer, id, object);
    if (SUCCEEDED(result) && (IsEqualIID(id, &IID_IDirectSoundBuffer8) || IsEqualIID(id, &IID_IDirectSoundBuffer)))
        watch_buffer(*object);
    return result;
}

static void watch_buffer(IDirectSoundBuffer8 *buffer)
{
    if (methods_of(buffer))
        return;
    for (int i = 0; i < 4; i++) {
        buffer_methods_t *entry = &methods[i];
        if (entry->table)
            continue;
        entry->play = buffer->lpVtbl->Play;
        entry->unlock = buffer->lpVtbl->Unlock;
        entry->query = buffer->lpVtbl->QueryInterface;
        entry->table = buffer->lpVtbl;
        vtable_replace((void **)&buffer->lpVtbl->Play, (void *)(ULONG_PTR)play);
        vtable_replace((void **)&buffer->lpVtbl->Unlock, (void *)(ULONG_PTR)unlock);
        vtable_replace((void **)&buffer->lpVtbl->QueryInterface, (void *)(ULONG_PTR)query);
        return;
    }
}

static HRESULT WINAPI create_buffer(IDirectSound8 *sound, const DSBUFFERDESC *description,
                                    IDirectSoundBuffer **buffer, IUnknown *outer)
{
    HRESULT result = real_create_buffer(sound, description, buffer, outer);
    if (FAILED(result)) {
        InterlockedIncrement(&failures);
        return result;
    }
    if (!(description->dwFlags & DSBCAPS_PRIMARYBUFFER)) {
        InterlockedIncrement(&buffers);
        watch_buffer((IDirectSoundBuffer8 *)*buffer);
    }
    return result;
}

HRESULT WINAPI sound_create(const GUID *device, void **sound, void *outer)
{
    IDirectSound8 **created = (IDirectSound8 **)sound;
    HRESULT result = DirectSoundCreate8(device, created, outer);
    log_line("DirectSound: %08lX", result);
    if (SUCCEEDED(result) && options.seconds) {
        if (!real_create_buffer)
            real_create_buffer = (*created)->lpVtbl->CreateSoundBuffer;
        vtable_replace((void **)&(*created)->lpVtbl->CreateSoundBuffer, (void *)(ULONG_PTR)create_buffer);
    }
    return result;
}

void sound_report(void)
{
    log_line("sound: %ld buffers, %ld started, %ld failures, %lld KB, peak %ld of 32767", buffers, plays, failures,
             written / 1024, peak);
}
