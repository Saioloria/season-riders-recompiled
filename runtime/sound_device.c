#define COBJMACROS
#include <windows.h>
#include <mmreg.h>
#include <dsound.h>

#include "sound_device.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "guest.h"
#include "knock.h"
#include "log.h"
#include "mixer.h"
#include "options.h"
#include "pointer.h"

#pragma warning(disable : 4100)

#define BLOCK 256
#define WRITE_AHEAD 1024
#define LOWEST_FREQUENCY 100
#define HIGHEST_FREQUENCY 200000

#define MISSING(result, name, ...)                                                                                      \
    static result WINAPI name(__VA_ARGS__)                                                                              \
    {                                                                                                                   \
        log_line("sound: the game calls %s, which is not there", #name);                                                \
        return (result)DSERR_UNSUPPORTED;                                                                               \
    }

typedef struct {
    IDirectSoundBuffer8 buffer;
    IDirectSound3DBuffer space;
    LONG references;
    bool primary;
    uint32_t own_frequency;
    place_t next_place;
    voice_t voice;
} sound_buffer_t;

static IDirectSound8 device;
static IDirectSound3DListener listener;
static SRWLOCK lock = SRWLOCK_INIT;
static voice_t *voices;
static ear_t ear = {{0, 0, 0}, {0, 0, 1}, {0, 1, 0}}, next_ear = {{0, 0, 0}, {0, 0, 1}, {0, 1, 0}};
static SDL_AudioStream *stream;
static SDL_AudioSpec format;
static LONG device_references;
static float loudest;
static uint64_t frames_mixed, busy;

static sound_buffer_t *buffer_of(IDirectSoundBuffer8 *buffer)
{
    return CONTAINING_RECORD(buffer, sound_buffer_t, buffer);
}

static sound_buffer_t *space_of(IDirectSound3DBuffer *space)
{
    return CONTAINING_RECORD(space, sound_buffer_t, space);
}

static uint32_t block_of(const voice_t *voice)
{
    return (uint32_t)(voice->channels * voice->bits / 8);
}

static void SDLCALL fill(void *unused, SDL_AudioStream *target, int additional, int total)
{
    static float output[BLOCK * MIXER_CHANNELS];
    (void)unused;
    (void)total;
    const int size = BLOCK * format.channels * (int)sizeof *output;
    for (int left = additional; left > 0; left -= size) {
        uint64_t started = SDL_GetPerformanceCounter();
        bool focused = pointer_focused();
        AcquireSRWLockExclusive(&lock);
        mixer_mix(voices, &ear, focused, output, format.channels, BLOCK, format.freq);
        ReleaseSRWLockExclusive(&lock);
        busy += SDL_GetPerformanceCounter() - started;
        frames_mixed += BLOCK;
        for (int i = 0; options.seconds && i < BLOCK * format.channels; i++)
            loudest = SDL_max(loudest, SDL_fabsf(output[i]));
        SDL_PutAudioStreamData(target, output, size);
    }
}

static void choose_driver(void)
{
    if (!options.seconds)
        return;
    SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, options.sound[0] ? "disk" : "dummy", SDL_HINT_OVERRIDE);
    if (options.sound[0])
        SDL_SetHint(SDL_HINT_AUDIO_DISK_OUTPUT_FILE, options.sound);
}

static int usable_channels(int channels)
{
    return channels >= 8 ? 8 : channels >= 6 ? 6 : channels >= 4 ? 4 : 2;
}

static bool open_device(void)
{
    choose_driver();
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
        return false;
    if (!SDL_GetAudioDeviceFormat(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &format, NULL))
        format = (SDL_AudioSpec){SDL_AUDIO_F32, 2, 48000};
    format.format = SDL_AUDIO_F32;
    format.channels = usable_channels(format.channels);
    stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &format, fill, NULL);
    if (stream && SDL_ResumeAudioStreamDevice(stream))
        return true;
    SDL_DestroyAudioStream(stream);
    stream = NULL;
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    return false;
}

static void close_device(void)
{
    SDL_DestroyAudioStream(stream);
    stream = NULL;
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

static ULONG WINAPI buffer_add_reference(IDirectSoundBuffer8 *buffer)
{
    return (ULONG)InterlockedIncrement(&buffer_of(buffer)->references);
}

static ULONG release(sound_buffer_t *sound)
{
    LONG left = InterlockedDecrement(&sound->references);
    if (left > 0)
        return (ULONG)left;
    AcquireSRWLockExclusive(&lock);
    for (voice_t **voice = &voices; *voice; voice = &(*voice)->next) {
        if (*voice != &sound->voice)
            continue;
        *voice = sound->voice.next;
        break;
    }
    ReleaseSRWLockExclusive(&lock);
    guest_memory_free(sound->voice.data);
    free(sound);
    return 0;
}

static ULONG WINAPI buffer_release(IDirectSoundBuffer8 *buffer)
{
    return release(buffer_of(buffer));
}

static HRESULT WINAPI buffer_query(IDirectSoundBuffer8 *buffer, REFIID id, void **object)
{
    sound_buffer_t *sound = buffer_of(buffer);
    *object = NULL;
    if (IsEqualIID(id, &IID_IDirectSound3DListener) && sound->primary) {
        *object = &listener;
        return DS_OK;
    }
    if (IsEqualIID(id, &IID_IDirectSound3DBuffer) && sound->voice.spatial)
        *object = &sound->space;
    else if (IsEqualIID(id, &IID_IUnknown) || IsEqualIID(id, &IID_IDirectSoundBuffer) ||
             IsEqualIID(id, &IID_IDirectSoundBuffer8))
        *object = buffer;
    if (!*object) {
        log_line("sound: the game asks for an unknown part of a buffer, %08lX", id->Data1);
        return E_NOINTERFACE;
    }
    InterlockedIncrement(&sound->references);
    return DS_OK;
}

static HRESULT WINAPI buffer_position(IDirectSoundBuffer8 *buffer, DWORD *play, DWORD *write)
{
    const voice_t *voice = &buffer_of(buffer)->voice;
    AcquireSRWLockShared(&lock);
    uint32_t frame = (uint32_t)voice->position;
    uint32_t ahead = voice->playing ? frame + WRITE_AHEAD : frame;
    ReleaseSRWLockShared(&lock);
    if (play)
        *play = frame * block_of(voice);
    if (write)
        *write = ahead % SDL_max(mixer_frames(voice), 1) * block_of(voice);
    return DS_OK;
}

static HRESULT WINAPI buffer_volume(IDirectSoundBuffer8 *buffer, LONG *volume)
{
    *volume = buffer_of(buffer)->voice.volume;
    return DS_OK;
}

static HRESULT WINAPI buffer_frequency(IDirectSoundBuffer8 *buffer, DWORD *frequency)
{
    *frequency = buffer_of(buffer)->voice.frequency;
    return DS_OK;
}

static HRESULT WINAPI buffer_status(IDirectSoundBuffer8 *buffer, DWORD *status)
{
    const voice_t *voice = &buffer_of(buffer)->voice;
    AcquireSRWLockShared(&lock);
    *status = !voice->playing ? 0 : DSBSTATUS_PLAYING | (voice->looping ? DSBSTATUS_LOOPING : 0);
    ReleaseSRWLockShared(&lock);
    return DS_OK;
}

static HRESULT WINAPI buffer_lock(IDirectSoundBuffer8 *buffer, DWORD offset, DWORD size, void **first,
                                  DWORD *first_size, void **second, DWORD *second_size, DWORD flags)
{
    const voice_t *voice = &buffer_of(buffer)->voice;
    if (flags & DSBLOCK_FROMWRITECURSOR)
        buffer_position(buffer, NULL, &offset);
    if (flags & DSBLOCK_ENTIREBUFFER)
        size = voice->size;
    if (!voice->data || offset >= voice->size || size > voice->size)
        return DSERR_INVALIDPARAM;
    *first = voice->data + offset;
    *first_size = min(size, voice->size - offset);
    if (second)
        *second = size > *first_size ? voice->data : NULL;
    if (second_size)
        *second_size = size - *first_size;
    return DS_OK;
}

static HRESULT WINAPI buffer_unlock(IDirectSoundBuffer8 *buffer, void *first, DWORD first_size, void *second,
                                    DWORD second_size)
{
    return DS_OK;
}

static HRESULT WINAPI buffer_play(IDirectSoundBuffer8 *buffer, DWORD reserved, DWORD priority, DWORD flags)
{
    voice_t *voice = &buffer_of(buffer)->voice;
    AcquireSRWLockExclusive(&lock);
    voice->looping = (flags & DSBPLAY_LOOPING) != 0;
    if (!voice->playing)
        voice->started = false;
    voice->playing = true;
    ReleaseSRWLockExclusive(&lock);
    return DS_OK;
}

static HRESULT WINAPI buffer_stop(IDirectSoundBuffer8 *buffer)
{
    AcquireSRWLockExclusive(&lock);
    buffer_of(buffer)->voice.playing = false;
    ReleaseSRWLockExclusive(&lock);
    return DS_OK;
}

static HRESULT WINAPI buffer_set_position(IDirectSoundBuffer8 *buffer, DWORD position)
{
    voice_t *voice = &buffer_of(buffer)->voice;
    if (position >= voice->size)
        return DSERR_INVALIDPARAM;
    AcquireSRWLockExclusive(&lock);
    voice->position = position / block_of(voice);
    ReleaseSRWLockExclusive(&lock);
    return DS_OK;
}

static HRESULT WINAPI buffer_set_format(IDirectSoundBuffer8 *buffer, const WAVEFORMATEX *wanted)
{
    return buffer_of(buffer)->primary ? DS_OK : DSERR_INVALIDCALL;
}

static HRESULT WINAPI buffer_set_volume(IDirectSoundBuffer8 *buffer, LONG volume)
{
    if (volume > DSBVOLUME_MAX || volume < DSBVOLUME_MIN)
        return DSERR_INVALIDPARAM;
    buffer_of(buffer)->voice.volume = volume;
    return DS_OK;
}

static HRESULT WINAPI buffer_set_pan(IDirectSoundBuffer8 *buffer, LONG pan)
{
    if (pan > DSBPAN_RIGHT || pan < DSBPAN_LEFT)
        return DSERR_INVALIDPARAM;
    buffer_of(buffer)->voice.pan = pan;
    return DS_OK;
}

static HRESULT WINAPI buffer_set_frequency(IDirectSoundBuffer8 *buffer, DWORD frequency)
{
    sound_buffer_t *sound = buffer_of(buffer);
    if (frequency == DSBFREQUENCY_ORIGINAL)
        frequency = sound->own_frequency;
    if (frequency < LOWEST_FREQUENCY || frequency > HIGHEST_FREQUENCY)
        return DSERR_INVALIDPARAM;
    sound->voice.frequency = frequency;
    return DS_OK;
}

static HRESULT WINAPI buffer_restore(IDirectSoundBuffer8 *buffer)
{
    return DS_OK;
}

MISSING(HRESULT, buffer_caps, IDirectSoundBuffer8 *buffer, DSBCAPS *caps)
MISSING(HRESULT, buffer_format, IDirectSoundBuffer8 *buffer, WAVEFORMATEX *out, DWORD size, DWORD *written)
MISSING(HRESULT, buffer_pan, IDirectSoundBuffer8 *buffer, LONG *pan)
MISSING(HRESULT, buffer_initialize, IDirectSoundBuffer8 *buffer, IDirectSound *sound, const DSBUFFERDESC *description)
MISSING(HRESULT, buffer_set_effects, IDirectSoundBuffer8 *buffer, DWORD count, DSEFFECTDESC *effects, DWORD *results)
MISSING(HRESULT, buffer_acquire, IDirectSoundBuffer8 *buffer, DWORD flags, DWORD count, DWORD *results)
MISSING(HRESULT, buffer_path, IDirectSoundBuffer8 *buffer, REFGUID object, DWORD index, REFGUID id, void **out)

static IDirectSoundBuffer8Vtbl buffer_table = {
    buffer_query,        buffer_add_reference, buffer_release,    buffer_caps,         buffer_position,
    buffer_format,       buffer_volume,        buffer_pan,        buffer_frequency,    buffer_status,
    buffer_initialize,   buffer_lock,          buffer_play,       buffer_set_position, buffer_set_format,
    buffer_set_volume,   buffer_set_pan,       buffer_set_frequency, buffer_stop,      buffer_unlock,
    buffer_restore,      buffer_set_effects,   buffer_acquire,    buffer_path,
};

static HRESULT WINAPI space_query(IDirectSound3DBuffer *space, REFIID id, void **object)
{
    return buffer_query(&space_of(space)->buffer, id, object);
}

static ULONG WINAPI space_add_reference(IDirectSound3DBuffer *space)
{
    return buffer_add_reference(&space_of(space)->buffer);
}

static ULONG WINAPI space_release(IDirectSound3DBuffer *space)
{
    return release(space_of(space));
}

static HRESULT change_place(IDirectSound3DBuffer *space, const place_t *place, DWORD apply)
{
    sound_buffer_t *sound = space_of(space);
    sound->next_place = *place;
    if (apply == DS3D_DEFERRED)
        return DS_OK;
    AcquireSRWLockExclusive(&lock);
    sound->voice.place = *place;
    ReleaseSRWLockExclusive(&lock);
    return DS_OK;
}

static HRESULT WINAPI space_set_cone(IDirectSound3DBuffer *space, DWORD inner, DWORD outer, DWORD apply)
{
    place_t place = space_of(space)->next_place;
    if (inner > outer || outer > 360)
        return DSERR_INVALIDPARAM;
    place.inner_cone = (int)inner;
    place.outer_cone = (int)outer;
    return change_place(space, &place, apply);
}

static HRESULT WINAPI space_set_direction(IDirectSound3DBuffer *space, D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD apply)
{
    place_t place = space_of(space)->next_place;
    place.cone_direction = (vector_t){x, y, z};
    return change_place(space, &place, apply);
}

static HRESULT WINAPI space_set_cone_volume(IDirectSound3DBuffer *space, LONG volume, DWORD apply)
{
    place_t place = space_of(space)->next_place;
    if (volume > DSBVOLUME_MAX || volume < DSBVOLUME_MIN)
        return DSERR_INVALIDPARAM;
    place.cone_volume = volume;
    return change_place(space, &place, apply);
}

static HRESULT WINAPI space_set_farthest(IDirectSound3DBuffer *space, D3DVALUE distance, DWORD apply)
{
    place_t place = space_of(space)->next_place;
    if (!(distance >= place.nearest))
        return DSERR_INVALIDPARAM;
    place.farthest = distance;
    return change_place(space, &place, apply);
}

static HRESULT WINAPI space_set_nearest(IDirectSound3DBuffer *space, D3DVALUE distance, DWORD apply)
{
    place_t place = space_of(space)->next_place;
    if (!(distance > 0.0f) || distance > place.farthest)
        return DSERR_INVALIDPARAM;
    place.nearest = distance;
    return change_place(space, &place, apply);
}

static HRESULT WINAPI space_set_position(IDirectSound3DBuffer *space, D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD apply)
{
    place_t place = space_of(space)->next_place;
    place.position = (vector_t){x, y, z};
    return change_place(space, &place, apply);
}

MISSING(HRESULT, space_all, IDirectSound3DBuffer *space, DS3DBUFFER *out)
MISSING(HRESULT, space_cone, IDirectSound3DBuffer *space, DWORD *inner, DWORD *outer)
MISSING(HRESULT, space_direction, IDirectSound3DBuffer *space, D3DVECTOR *out)
MISSING(HRESULT, space_cone_volume, IDirectSound3DBuffer *space, LONG *volume)
MISSING(HRESULT, space_farthest, IDirectSound3DBuffer *space, D3DVALUE *distance)
MISSING(HRESULT, space_nearest, IDirectSound3DBuffer *space, D3DVALUE *distance)
MISSING(HRESULT, space_mode, IDirectSound3DBuffer *space, DWORD *mode)
MISSING(HRESULT, space_position, IDirectSound3DBuffer *space, D3DVECTOR *out)
MISSING(HRESULT, space_speed, IDirectSound3DBuffer *space, D3DVECTOR *out)
MISSING(HRESULT, space_set_all, IDirectSound3DBuffer *space, const DS3DBUFFER *all, DWORD apply)
MISSING(HRESULT, space_set_mode, IDirectSound3DBuffer *space, DWORD mode, DWORD apply)
MISSING(HRESULT, space_set_speed, IDirectSound3DBuffer *space, D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD apply)

static IDirectSound3DBufferVtbl space_table = {
    space_query,         space_add_reference, space_release,         space_all,          space_cone,
    space_direction,     space_cone_volume,   space_farthest,        space_nearest,      space_mode,
    space_position,      space_speed,         space_set_all,         space_set_cone,     space_set_direction,
    space_set_cone_volume, space_set_farthest, space_set_nearest,    space_set_mode,     space_set_position,
    space_set_speed,
};

static HRESULT WINAPI listener_query(IDirectSound3DListener *self, REFIID id, void **object)
{
    *object = NULL;
    return E_NOINTERFACE;
}

static ULONG WINAPI listener_reference(IDirectSound3DListener *self)
{
    return 1;
}

static HRESULT WINAPI listener_commit(IDirectSound3DListener *self)
{
    AcquireSRWLockExclusive(&lock);
    ear = next_ear;
    for (voice_t *voice = voices; voice; voice = voice->next)
        voice->place = CONTAINING_RECORD(voice, sound_buffer_t, voice)->next_place;
    ReleaseSRWLockExclusive(&lock);
    return DS_OK;
}

static HRESULT change_ear(DWORD apply)
{
    if (apply == DS3D_DEFERRED)
        return DS_OK;
    AcquireSRWLockExclusive(&lock);
    ear = next_ear;
    ReleaseSRWLockExclusive(&lock);
    return DS_OK;
}

static HRESULT WINAPI listener_turn(IDirectSound3DListener *self, D3DVALUE x, D3DVALUE y, D3DVALUE z, D3DVALUE top_x,
                                    D3DVALUE top_y, D3DVALUE top_z, DWORD apply)
{
    next_ear.front = (vector_t){x, y, z};
    next_ear.top = (vector_t){top_x, top_y, top_z};
    return change_ear(apply);
}

static HRESULT WINAPI listener_move(IDirectSound3DListener *self, D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD apply)
{
    next_ear.position = (vector_t){x, y, z};
    return change_ear(apply);
}

static HRESULT WINAPI listener_speed(IDirectSound3DListener *self, D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD apply)
{
    static bool told;
    if (!told && (x != 0.0f || y != 0.0f || z != 0.0f))
        log_line("sound: the listener moves with %g %g %g, which changes no pitch here", x, y, z);
    told |= x != 0.0f || y != 0.0f || z != 0.0f;
    return DS_OK;
}

MISSING(HRESULT, listener_all, IDirectSound3DListener *self, DS3DLISTENER *out)
MISSING(HRESULT, listener_distance, IDirectSound3DListener *self, D3DVALUE *out)
MISSING(HRESULT, listener_doppler, IDirectSound3DListener *self, D3DVALUE *out)
MISSING(HRESULT, listener_orientation, IDirectSound3DListener *self, D3DVECTOR *front, D3DVECTOR *top)
MISSING(HRESULT, listener_position, IDirectSound3DListener *self, D3DVECTOR *out)
MISSING(HRESULT, listener_rolloff, IDirectSound3DListener *self, D3DVALUE *out)
MISSING(HRESULT, listener_velocity, IDirectSound3DListener *self, D3DVECTOR *out)
MISSING(HRESULT, listener_set_all, IDirectSound3DListener *self, const DS3DLISTENER *all, DWORD apply)
MISSING(HRESULT, listener_set_distance, IDirectSound3DListener *self, D3DVALUE factor, DWORD apply)
MISSING(HRESULT, listener_set_doppler, IDirectSound3DListener *self, D3DVALUE factor, DWORD apply)
MISSING(HRESULT, listener_set_rolloff, IDirectSound3DListener *self, D3DVALUE factor, DWORD apply)

static IDirectSound3DListenerVtbl listener_table = {
    listener_query,        listener_reference,   listener_reference, listener_all,          listener_distance,
    listener_doppler,      listener_orientation, listener_position,  listener_rolloff,      listener_velocity,
    listener_set_all,      listener_set_distance, listener_set_doppler, listener_turn,      listener_move,
    listener_set_rolloff,  listener_speed,       listener_commit,
};

static bool use_format(voice_t *voice, const DSBUFFERDESC *description)
{
    const WAVEFORMATEX *wave = description->lpwfxFormat;
    if (!wave || (wave->wFormatTag != WAVE_FORMAT_PCM && wave->wFormatTag != WAVE_FORMAT_EXTENSIBLE) ||
        (wave->wBitsPerSample != 8 && wave->wBitsPerSample != 16) || wave->nChannels < 1 || wave->nChannels > 2)
        return false;
    voice->channels = wave->nChannels;
    voice->bits = wave->wBitsPerSample;
    voice->frequency = wave->nSamplesPerSec;
    voice->size = description->dwBufferBytes - description->dwBufferBytes % block_of(voice);
    voice->data = voice->size ? guest_memory(voice->size) : NULL;
    if (voice->data && voice->bits == 8)
        memset(voice->data, 0x80, voice->size);
    return voice->data != NULL;
}

static HRESULT WINAPI device_create_buffer(IDirectSound8 *self, const DSBUFFERDESC *description,
                                           IDirectSoundBuffer **buffer, IUnknown *outer)
{
    DWORD flags = description->dwFlags;
    sound_buffer_t *sound = calloc(1, sizeof *sound);
    *buffer = NULL;
    if (!sound)
        return DSERR_OUTOFMEMORY;
    voice_t *voice = &sound->voice;
    sound->buffer.lpVtbl = &buffer_table;
    sound->space.lpVtbl = &space_table;
    sound->references = 1;
    sound->primary = (flags & DSBCAPS_PRIMARYBUFFER) != 0;
    voice->place = sound->next_place = mixer_default_place;
    voice->spatial = !sound->primary && (flags & DSBCAPS_CTRL3D);
    voice->silent_when_far = (flags & DSBCAPS_MUTE3DATMAXDISTANCE) != 0;
    voice->in_background = (flags & (DSBCAPS_GLOBALFOCUS | DSBCAPS_STICKYFOCUS)) != 0;
    voice->channels = 2;
    voice->bits = 16;
    if (!sound->primary && (!use_format(voice, description) || (options.original && voice->spatial && voice->channels != 1))) {
        guest_memory_free(voice->data);
        free(sound);
        return DSERR_INVALIDPARAM;
    }
    sound->own_frequency = voice->frequency;
    AcquireSRWLockExclusive(&lock);
    voice->next = voices;
    voices = voice;
    ReleaseSRWLockExclusive(&lock);
    *buffer = (IDirectSoundBuffer *)&sound->buffer;
    return DS_OK;
}

void sound_device_knock(int volume)
{
    static sound_buffer_t knock;
    static int16_t samples[KNOCK_SAMPLES];
    voice_t *voice = &knock.voice;
    AcquireSRWLockExclusive(&lock);
    if (!voice->data) {
        knock_fill(samples);
        *voice = (voice_t){.data = (uint8_t *)samples, .size = sizeof samples, .channels = 1, .bits = 16, .frequency = KNOCK_RATE, .place = mixer_default_place, .next = voices};
        knock.next_place = mixer_default_place;
        voices = voice;
    }
    voice->volume = volume;
    voice->position = 0.0;
    voice->started = false;
    voice->playing = volume > DSBVOLUME_MIN;
    ReleaseSRWLockExclusive(&lock);
}

static HRESULT WINAPI device_query(IDirectSound8 *self, REFIID id, void **object)
{
    *object = NULL;
    log_line("sound: the game asks for an unknown part of the device, %08lX", id->Data1);
    return E_NOINTERFACE;
}

static ULONG WINAPI device_add_reference(IDirectSound8 *self)
{
    return (ULONG)InterlockedIncrement(&device_references);
}

static ULONG WINAPI device_release(IDirectSound8 *self)
{
    LONG left = InterlockedDecrement(&device_references);
    if (!left)
        close_device();
    return (ULONG)left;
}

static HRESULT WINAPI device_cooperate(IDirectSound8 *self, HWND window, DWORD level)
{
    return DS_OK;
}

MISSING(HRESULT, device_caps, IDirectSound8 *self, DSCAPS *caps)
MISSING(HRESULT, device_duplicate, IDirectSound8 *self, IDirectSoundBuffer *from, IDirectSoundBuffer **to)
MISSING(HRESULT, device_compact, IDirectSound8 *self)
MISSING(HRESULT, device_speakers, IDirectSound8 *self, DWORD *speakers)
MISSING(HRESULT, device_set_speakers, IDirectSound8 *self, DWORD speakers)
MISSING(HRESULT, device_initialize, IDirectSound8 *self, const GUID *id)
MISSING(HRESULT, device_certified, IDirectSound8 *self, DWORD *certified)

static IDirectSound8Vtbl device_table = {
    device_query,     device_add_reference, device_release, device_create_buffer, device_caps,         device_duplicate,
    device_cooperate, device_compact,       device_speakers, device_set_speakers, device_initialize,   device_certified,
};

bool sound_device_create(IDirectSound8 **sound)
{
    if (!stream && !open_device()) {
        log_line("SDL opens no sound: %s", SDL_GetError());
        return false;
    }
    device.lpVtbl = &device_table;
    listener.lpVtbl = &listener_table;
    device_references++;
    *sound = &device;
    log_line("SDL plays the sound: %s, %d channels, %d Hz", SDL_GetCurrentAudioDriver(), format.channels, format.freq);
    return true;
}

void sound_device_report(void)
{
    if (!stream || !frames_mixed)
        return;
    double seconds = (double)frames_mixed / format.freq;
    double work = (double)busy / (double)SDL_GetPerformanceFrequency();
    log_line("sound: %.1f s mixed, loudest %.3f, the mixer takes %.2f %% of the time", seconds, loudest,
             100.0 * work / seconds);
}
