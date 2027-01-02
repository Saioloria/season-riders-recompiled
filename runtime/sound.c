#define COBJMACROS
#include "sound.h"

#include <initguid.h>
#include <mmreg.h>
#include <dsound.h>
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "guest.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "settings.h"
#include "sound_device.h"
#include "view.h"
#include "vtable.h"

#define VOICES 1024
#define SILENCE (-10000)
#define HALF_AS_LOUD 4000.0
#define STREAM_SAMPLE 0x78
#define SAMPLE_READ 0x28
#define CLASS_SAMPLE 0x18

typedef struct {
    IDirectSoundBuffer8Vtbl *table;
    HRESULT(WINAPI *play)(IDirectSoundBuffer8 *, DWORD, DWORD, DWORD);
    HRESULT(WINAPI *unlock)(IDirectSoundBuffer8 *, void *, DWORD, void *, DWORD);
    HRESULT(WINAPI *query)(IDirectSoundBuffer8 *, REFIID, void **);
    HRESULT(WINAPI *set_volume)(IDirectSoundBuffer8 *, LONG);
    ULONG(WINAPI *release)(IDirectSoundBuffer8 *);
} buffer_methods_t;

static HRESULT(WINAPI *real_create_buffer)(IDirectSound8 *, const DSBUFFERDESC *, IDirectSoundBuffer **, IUnknown *);
static buffer_methods_t methods[4];
static volatile LONG buffers, plays, failures, peak;
static volatile LONG64 written;

typedef struct {
    IDirectSoundBuffer8 *buffer;
    LONG volume;
    bool music;
} voice_t;

static voice_t voices[VOICES];
static SRWLOCK voices_lock = SRWLOCK_INIT;

static buffer_methods_t *methods_of(IDirectSoundBuffer8 *buffer)
{
    for (int i = 0; i < 4; i++)
        if (methods[i].table == buffer->lpVtbl)
            return &methods[i];
    return NULL;
}

LONG sound_loudness(int level, LONG volume)
{
    if (level <= 0)
        return SILENCE;
    return max(SILENCE, volume + (LONG)(HALF_AS_LOUD * log10((double)level / SETTING_STEPS)));
}

static bool plays_music(void)
{
    mach_enter();
    uint32_t stream = g_edi, sample = 0;
    mach_leave();
    if (stream && guest_readable(stream + STREAM_SAMPLE, sizeof sample))
        sample = MEM32(stream + STREAM_SAMPLE);
    if (!sample || !guest_readable(sample, SAMPLE_READ) || view_class(sample) != CLASS_SAMPLE)
        return false;
    const char *name = view_name(sample);
    return guest_readable(guest_address(name), sizeof "MainTheme") && (!strncmp(name, "MU_", 3) || !strncmp(name, "MainTheme", 9));
}

static LONG loudness_of(const voice_t *voice)
{
    return sound_loudness(voice->music ? settings.music : settings.effects, voice->volume);
}

static voice_t *voice_of(IDirectSoundBuffer8 *buffer, bool add)
{
    voice_t *empty = NULL;
    for (int i = 0; i < VOICES; i++) {
        if (voices[i].buffer == buffer)
            return &voices[i];
        if (!voices[i].buffer && !empty)
            empty = &voices[i];
    }
    if (!add || !empty)
        return NULL;
    *empty = (voice_t){buffer, 0, false};
    return empty;
}

static HRESULT WINAPI set_volume(IDirectSoundBuffer8 *buffer, LONG volume)
{
    AcquireSRWLockExclusive(&voices_lock);
    voice_t *voice = voice_of(buffer, true);
    if (voice)
        voice->volume = volume;
    HRESULT result = methods_of(buffer)->set_volume(buffer, voice ? loudness_of(voice) : volume);
    ReleaseSRWLockExclusive(&voices_lock);
    return result;
}

static ULONG WINAPI release(IDirectSoundBuffer8 *buffer)
{
    AcquireSRWLockExclusive(&voices_lock);
    ULONG left = methods_of(buffer)->release(buffer);
    voice_t *voice = left ? NULL : voice_of(buffer, false);
    if (voice)
        voice->buffer = NULL;
    ReleaseSRWLockExclusive(&voices_lock);
    return left;
}

void sound_settings_changed(void)
{
    AcquireSRWLockExclusive(&voices_lock);
    for (int i = 0; i < VOICES; i++)
        if (voices[i].buffer)
            methods_of(voices[i].buffer)->set_volume(voices[i].buffer, loudness_of(&voices[i]));
    ReleaseSRWLockExclusive(&voices_lock);
}

void sound_try_effects(void)
{
    sound_device_knock(sound_loudness(settings.effects, 0));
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
    bool music = plays_music();
    AcquireSRWLockExclusive(&voices_lock);
    voice_t *voice = voice_of(buffer, true);
    if (voice) {
        voice->music = music;
        methods_of(buffer)->set_volume(buffer, loudness_of(voice));
    }
    ReleaseSRWLockExclusive(&voices_lock);
    HRESULT result = methods_of(buffer)->play(buffer, reserved, priority, flags);
    InterlockedIncrement(FAILED(result) ? &failures : &plays);
    return result;
}

static HRESULT WINAPI unlock(IDirectSoundBuffer8 *buffer, void *first, DWORD first_size, void *second,
                             DWORD second_size)
{
    if (options.seconds) {
        measure(first, first_size);
        measure(second, second_size);
    }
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
        entry->set_volume = buffer->lpVtbl->SetVolume;
        entry->release = buffer->lpVtbl->Release;
        entry->table = buffer->lpVtbl;
        vtable_replace((void **)&buffer->lpVtbl->Play, (void *)(ULONG_PTR)play);
        vtable_replace((void **)&buffer->lpVtbl->Unlock, (void *)(ULONG_PTR)unlock);
        vtable_replace((void **)&buffer->lpVtbl->QueryInterface, (void *)(ULONG_PTR)query);
        vtable_replace((void **)&buffer->lpVtbl->SetVolume, (void *)(ULONG_PTR)set_volume);
        vtable_replace((void **)&buffer->lpVtbl->Release, (void *)(ULONG_PTR)release);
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
    HRESULT result = DS_OK;
#ifdef SR_PORTABLE
    (void)device;
    (void)outer;
    if (!sound_device_create(created))
        return DSERR_NODRIVER;
#else
    if (options.original || !sound_device_create(created)) {
        result = DirectSoundCreate8(device, created, outer);
        log_line("DirectSound: %08lX", result);
    }
#endif
    if (SUCCEEDED(result) && !options.original) {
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
    sound_device_report();
    AcquireSRWLockShared(&voices_lock);
    for (int i = 0; i < VOICES; i++)
        if (voices[i].buffer)
            log_line("sound: %s at %ld, the game wants %ld", voices[i].music ? "music" : "effect",
                     loudness_of(&voices[i]), voices[i].volume);
    ReleaseSRWLockShared(&voices_lock);
}
