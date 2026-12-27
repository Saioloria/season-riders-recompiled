#define COBJMACROS
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <dinput.h>

#include "input.h"
#include "log.h"
#include "objects.h"
#include "shim.h"

static int system_input, keyboard;

METHOD(object, QueryInterface, 3)
{
    RETURN(E_NOINTERFACE);
}

METHOD(object, AddRef, 1)
{
    RETURN(2);
}

METHOD(object, Release, 1)
{
    RETURN(1);
}

METHOD(input, CreateDevice, 4)
{
    const GUID *id = APTR(1);
    bool known = id->Data1 == 0x6F1D2B61;
    if (!known)
        log_line("DirectInput: the game asks for the unknown device %08lX", (unsigned long)id->Data1);
    MEM32(A32(2)) = known ? guest_object(GUEST_INPUT_DEVICE, &keyboard) : 0;
    RETURN(known ? DI_OK : DIERR_DEVICENOTREG);
}

METHOD(device, SetDataFormat, 2)
{
    RETURN(DI_OK);
}

METHOD(device, SetCooperativeLevel, 3)
{
    RETURN(input_open((HWND)(uintptr_t)A32(1)) ? DI_OK : DIERR_INVALIDPARAM);
}

METHOD(device, Acquire, 1)
{
    RETURN(DI_OK);
}

METHOD(device, Unacquire, 1)
{
    RETURN(DI_OK);
}

METHOD(device, GetDeviceState, 3)
{
    input_read(A32(1), APTR(2));
    RETURN(DI_OK);
}

FUNCTION(DirectInput8Create, 5)
{
    MEM32(A32(3)) = guest_object(GUEST_INPUT, &system_input);
    RETURN(DI_OK);
}

#define D(name) SLOT(IDirectInputDevice8A, device, name)

void input_objects_register(void)
{
    static const method_t input[] = {FIRST(IDirectInput8A, object), SLOT(IDirectInput8A, input, CreateDevice), {0}};
    static const method_t device[] = {FIRST(IDirectInputDevice8A, object), D(SetDataFormat), D(SetCooperativeLevel), D(Acquire), D(Unacquire), D(GetDeviceState), {0}};
    static const win32hle_shim functions[] = {ENTRY(DirectInput8Create), {0}};
    objects_add(GUEST_INPUT, "IDirectInput8A", input);
    objects_add(GUEST_INPUT_DEVICE, "IDirectInputDevice8A", device);
    win32hle_register(functions);
}
