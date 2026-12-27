#define COBJMACROS
#define DIRECTINPUT_VERSION 0x0800
#include "input.h"

#include <initguid.h>
#include <dinput.h>

#include "engine_info.h"
#include "log.h"
#include "vtable.h"

static HRESULT(WINAPI *real_create_device)(IDirectInput8A *, REFGUID, IDirectInputDevice8A **, IUnknown *);
static HRESULT(WINAPI *real_state)(IDirectInputDevice8A *, DWORD, void *);
static HRESULT(WINAPI *real_acquire)(IDirectInputDevice8A *);
static HRESULT(WINAPI *real_cooperate)(IDirectInputDevice8A *, HWND, DWORD);
static IDirectInputDevice8A *keyboard;

static HRESULT WINAPI state(IDirectInputDevice8A *device, DWORD size, void *data)
{
    HRESULT result = device != keyboard || !input_is_open() ? real_state(device, size, data) : DI_OK;
    if (device == keyboard && SUCCEEDED(result))
        input_read(size, data);
    return result;
}

static HRESULT WINAPI acquire(IDirectInputDevice8A *device)
{
    HRESULT result = real_acquire(device);
    return device == keyboard && input_is_open() ? DI_OK : result;
}

static HRESULT WINAPI cooperate(IDirectInputDevice8A *device, HWND handle, DWORD flags)
{
    HRESULT result = real_cooperate(device, handle, flags);
    return device == keyboard && input_open(handle) ? DI_OK : result;
}

static void replace(void **slot, void *function, void **original)
{
    if (*slot != function)
        *original = *slot;
    vtable_replace(slot, function);
}

static HRESULT WINAPI create_device(IDirectInput8A *input, REFGUID id, IDirectInputDevice8A **device, IUnknown *outer)
{
    HRESULT result = real_create_device(input, id, device, outer);
    if (SUCCEEDED(result) && IsEqualGUID(id, &GUID_SysKeyboard)) {
        IDirectInputDevice8AVtbl *table = (*device)->lpVtbl;
        keyboard = *device;
        replace((void **)&table->GetDeviceState, (void *)(ULONG_PTR)state, (void **)&real_state);
        replace((void **)&table->Acquire, (void *)(ULONG_PTR)acquire, (void **)&real_acquire);
        replace((void **)&table->SetCooperativeLevel, (void *)(ULONG_PTR)cooperate, (void **)&real_cooperate);
    }
    return result;
}

HRESULT WINAPI input_create(HINSTANCE instance, DWORD version, const GUID *interface_id, void **input, void *outer)
{
    if ((ULONG_PTR)instance == engine_info.image_base)
        instance = GetModuleHandleA(NULL);
    HRESULT result = DirectInput8Create(instance, version, interface_id, input, outer);
    log_line("DirectInput: %08lX", result);
    if (SUCCEEDED(result)) {
        IDirectInput8A *created = *input;
        replace((void **)&created->lpVtbl->CreateDevice, (void *)(ULONG_PTR)create_device,
                (void **)&real_create_device);
    }
    return result;
}
