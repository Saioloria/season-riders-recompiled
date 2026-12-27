#define COBJMACROS
#include <windows.h>
#include <mmreg.h>
#include <dsound.h>

#include "objects.h"
#include "shim.h"
#include "sound.h"

typedef struct {
    DWORD size, flags, bytes, reserved;
    uint32_t format;
} description_t;

#define SOUND ((IDirectSound8 *)SELF)
#define BUFFER ((IDirectSoundBuffer8 *)SELF)
#define SPACE ((IDirectSound3DBuffer *)SELF)
#define EAR ((IDirectSound3DListener *)SELF)

METHOD(object, AddRef, 1)
{
    RETURN(IUnknown_AddRef((IUnknown *)SELF));
}

METHOD(object, Release, 1)
{
    void *self = SELF;
    ULONG left = IUnknown_Release((IUnknown *)self);
    if (!left)
        guest_object_gone(self);
    RETURN(left);
}

static uint32_t query(void *self, const GUID *id, uint32_t place)
{
    void *found = NULL;
    HRESULT result = IUnknown_QueryInterface((IUnknown *)self, id, &found);
    guest_kind_t kind = IsEqualGUID(id, &IID_IDirectSound3DListener) ? GUEST_SOUND_LISTENER : IsEqualGUID(id, &IID_IDirectSound3DBuffer) ? GUEST_SOUND_SPACE : GUEST_SOUND_BUFFER;
    MEM32(place) = SUCCEEDED(result) ? guest_object(kind, found) : 0;
    return (uint32_t)result;
}

METHOD(object, QueryInterface, 3)
{
    RETURN(query(SELF, APTR(1), A32(2)));
}

METHOD(sound, CreateSoundBuffer, 4)
{
    const description_t *from = APTR(1);
    DSBUFFERDESC wanted = {sizeof wanted, from->flags, from->bytes, 0, guest_pointer(from->format), {0}};
    IDirectSoundBuffer *made = NULL;
    HRESULT result = IDirectSound8_CreateSoundBuffer(SOUND, &wanted, &made, NULL);
    MEM32(A32(2)) = SUCCEEDED(result) ? guest_object(GUEST_SOUND_BUFFER, made) : 0;
    RETURN(result);
}

METHOD(sound, SetCooperativeLevel, 3)
{
    RETURN(IDirectSound8_SetCooperativeLevel(SOUND, (HWND)(uintptr_t)A32(1), A32(2)));
}

METHOD(buffer, GetCurrentPosition, 3)
{
    RETURN(IDirectSoundBuffer8_GetCurrentPosition(BUFFER, APTR(1), APTR(2)));
}

METHOD(buffer, GetVolume, 2)
{
    RETURN(IDirectSoundBuffer8_GetVolume(BUFFER, APTR(1)));
}

METHOD(buffer, GetFrequency, 2)
{
    RETURN(IDirectSoundBuffer8_GetFrequency(BUFFER, APTR(1)));
}

METHOD(buffer, GetStatus, 2)
{
    RETURN(IDirectSoundBuffer8_GetStatus(BUFFER, APTR(1)));
}

METHOD(buffer, Lock, 8)
{
    void *first = NULL, *second = NULL;
    DWORD first_size = 0, second_size = 0;
    HRESULT result = IDirectSoundBuffer8_Lock(BUFFER, A32(1), A32(2), &first, &first_size, &second, &second_size, A32(7));
    if (A32(3))
        MEM32(A32(3)) = guest_address(first);
    if (A32(4))
        MEM32(A32(4)) = first_size;
    if (A32(5))
        MEM32(A32(5)) = guest_address(second);
    if (A32(6))
        MEM32(A32(6)) = second_size;
    RETURN(result);
}

METHOD(buffer, Unlock, 5)
{
    RETURN(IDirectSoundBuffer8_Unlock(BUFFER, APTR(1), A32(2), APTR(3), A32(4)));
}

METHOD(buffer, Play, 4)
{
    RETURN(IDirectSoundBuffer8_Play(BUFFER, A32(1), A32(2), A32(3)));
}

METHOD(buffer, Stop, 1)
{
    RETURN(IDirectSoundBuffer8_Stop(BUFFER));
}

METHOD(buffer, Restore, 1)
{
    RETURN(IDirectSoundBuffer8_Restore(BUFFER));
}

METHOD(buffer, SetCurrentPosition, 2)
{
    RETURN(IDirectSoundBuffer8_SetCurrentPosition(BUFFER, A32(1)));
}

METHOD(buffer, SetFormat, 2)
{
    RETURN(IDirectSoundBuffer8_SetFormat(BUFFER, APTR(1)));
}

METHOD(buffer, SetVolume, 2)
{
    RETURN(IDirectSoundBuffer8_SetVolume(BUFFER, (LONG)A32(1)));
}

METHOD(buffer, SetPan, 2)
{
    RETURN(IDirectSoundBuffer8_SetPan(BUFFER, (LONG)A32(1)));
}

METHOD(buffer, SetFrequency, 2)
{
    RETURN(IDirectSoundBuffer8_SetFrequency(BUFFER, A32(1)));
}

METHOD(space, SetConeAngles, 4)
{
    RETURN(IDirectSound3DBuffer_SetConeAngles(SPACE, A32(1), A32(2), A32(3)));
}

METHOD(space, SetConeOrientation, 5)
{
    RETURN(IDirectSound3DBuffer_SetConeOrientation(SPACE, FLOAT_AT(1), FLOAT_AT(2), FLOAT_AT(3), A32(4)));
}

METHOD(space, SetConeOutsideVolume, 3)
{
    RETURN(IDirectSound3DBuffer_SetConeOutsideVolume(SPACE, (LONG)A32(1), A32(2)));
}

METHOD(space, SetMaxDistance, 3)
{
    RETURN(IDirectSound3DBuffer_SetMaxDistance(SPACE, FLOAT_AT(1), A32(2)));
}

METHOD(space, SetMinDistance, 3)
{
    RETURN(IDirectSound3DBuffer_SetMinDistance(SPACE, FLOAT_AT(1), A32(2)));
}

METHOD(space, SetPosition, 5)
{
    RETURN(IDirectSound3DBuffer_SetPosition(SPACE, FLOAT_AT(1), FLOAT_AT(2), FLOAT_AT(3), A32(4)));
}

METHOD(ear, SetOrientation, 8)
{
    RETURN(IDirectSound3DListener_SetOrientation(EAR, FLOAT_AT(1), FLOAT_AT(2), FLOAT_AT(3), FLOAT_AT(4), FLOAT_AT(5), FLOAT_AT(6), A32(7)));
}

METHOD(ear, SetPosition, 5)
{
    RETURN(IDirectSound3DListener_SetPosition(EAR, FLOAT_AT(1), FLOAT_AT(2), FLOAT_AT(3), A32(4)));
}

METHOD(ear, SetVelocity, 5)
{
    RETURN(IDirectSound3DListener_SetVelocity(EAR, FLOAT_AT(1), FLOAT_AT(2), FLOAT_AT(3), A32(4)));
}

METHOD(ear, CommitDeferredSettings, 1)
{
    RETURN(IDirectSound3DListener_CommitDeferredSettings(EAR));
}

FUNCTION(DirectSoundCreate8, 3)
{
    void *made = NULL;
    HRESULT result = sound_create(NULL, &made, NULL);
    MEM32(A32(1)) = SUCCEEDED(result) ? guest_object(GUEST_SOUND, made) : 0;
    RETURN(result);
}

#define B(name) SLOT(IDirectSoundBuffer8, buffer, name)
#define P(name) SLOT(IDirectSound3DBuffer, space, name)
#define E(name) SLOT(IDirectSound3DListener, ear, name)

void sound_objects_register(void)
{
    static const method_t sound[] = {FIRST(IDirectSound8, object), SLOT(IDirectSound8, sound, CreateSoundBuffer), SLOT(IDirectSound8, sound, SetCooperativeLevel), {0}};
    static const method_t buffer[] = {FIRST(IDirectSoundBuffer8, object), B(GetCurrentPosition), B(GetVolume), B(GetFrequency), B(GetStatus), B(Lock), B(Unlock), B(Play), B(Stop), B(Restore),
                                      B(SetCurrentPosition), B(SetFormat), B(SetVolume), B(SetPan), B(SetFrequency), {0}};
    static const method_t space[] = {FIRST(IDirectSound3DBuffer, object), P(SetConeAngles), P(SetConeOrientation), P(SetConeOutsideVolume), P(SetMaxDistance), P(SetMinDistance), P(SetPosition), {0}};
    static const method_t ear[] = {FIRST(IDirectSound3DListener, object), E(SetOrientation), E(SetPosition), E(SetVelocity), E(CommitDeferredSettings), {0}};
    static const win32hle_shim functions[] = {{"dsound.dll#11", own_DirectSoundCreate8}, {0}};
    objects_add(GUEST_SOUND, "IDirectSound8", sound);
    objects_add(GUEST_SOUND_BUFFER, "IDirectSoundBuffer8", buffer);
    objects_add(GUEST_SOUND_SPACE, "IDirectSound3DBuffer", space);
    objects_add(GUEST_SOUND_LISTENER, "IDirectSound3DListener", ear);
    win32hle_register(functions);
}
