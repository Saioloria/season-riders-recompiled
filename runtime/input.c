#define COBJMACROS
#define DIRECTINPUT_VERSION 0x0800
#include "input.h"

#include <SDL3/SDL.h>
#include <initguid.h>
#include <dinput.h>
#include <string.h>

#include "controls.h"
#include "direct3d.h"
#include "display.h"
#include "engine.h"
#include "game_fixes.h"
#include "engine_info.h"
#include "focus.h"
#include "font_pictures.h"
#include "gamepad.h"
#include "log.h"
#include "menu_extras.h"
#include "mouse.h"
#include "options.h"
#include "pointer.h"
#include "saving.h"
#include "settings_menu.h"
#include "shortcuts.h"
#include "start.h"
#include "vtable.h"

static HRESULT(WINAPI *real_create_device)(IDirectInput8A *, REFGUID, IDirectInputDevice8A **, IUnknown *);
static HRESULT(WINAPI *real_state)(IDirectInputDevice8A *, DWORD, void *);
static HRESULT(WINAPI *real_acquire)(IDirectInputDevice8A *);
static HRESULT(WINAPI *real_cooperate)(IDirectInputDevice8A *, HWND, DWORD);
static IDirectInputDevice8A *keyboard;
static SDL_Window *window;
static volatile bool test_keys[SDL_SCANCODE_COUNT];
static SDL_Joystick *test_pad;

static void read_keyboard(bool *pressed)
{
    static const int side_buttons[] = {SDL_BUTTON_MIDDLE, SDL_BUTTON_X1, SDL_BUTTON_X2};
    int count = 0;
    const bool *state = window ? SDL_GetKeyboardState(&count) : NULL;
    memset(pressed, 0, SDL_SCANCODE_COUNT);
    if (state)
        memcpy(pressed, state, (size_t)count);
    for (int i = 0; !options.seconds && i <= LAST_MOUSE_KEY - FIRST_MOUSE_KEY; i++)
        pressed[MOUSE_KEY + FIRST_MOUSE_KEY + i] = (mouse_buttons() & SDL_BUTTON_MASK(side_buttons[i])) != 0;
    for (int i = 0; options.seconds && i < SDL_SCANCODE_COUNT; i++)
        pressed[i] |= test_keys[i];
}

static void press_button(bool down, bool *was_down, int button)
{
    if (down != *was_down)
        mouse_press(button, down);
    *was_down = down;
}

static HRESULT WINAPI state(IDirectInputDevice8A *device, DWORD size, void *data)
{
    static bool clicking, turning;
    static bool pressed[SDL_SCANCODE_COUNT];
    controls_state_t controls;
    if (device != keyboard)
        return real_state(device, size, data);
    if (!window) {
        HRESULT result = real_state(device, size, data);
        if (FAILED(result))
            return result;
    }
    direct3d_keep_hooks();
    engine_run_queue();
    game_fixes_update();
    pointer_check_buttons();
    read_keyboard(pressed);
    settings_menu_update();
    font_pictures_update();
    if (settings_menu_waits()) {
        if (pointer_focused())
            settings_menu_capture(pressed);
        memset(pressed, 0, sizeof pressed);
    }
    bool alt = pressed[SDL_SCANCODE_LALT] || pressed[SDL_SCANCODE_RALT];
    display_update(pointer_focused() && alt && pressed[SDL_SCANCODE_RETURN]);
    controls_read(pressed, pointer_focused(), &controls);
    if (window)
        memset(data, 0, size);
    for (DWORD i = 0; i < min(size, sizeof controls.keys); i++)
        ((BYTE *)data)[i] |= controls.keys[i];
    menu_extras_update(controls.in_world);
    saving_update(controls.in_world);
    start_update(controls.in_world);
    focus_menu_key(controls.menu, controls.in_world);
    wheel_update(&controls.wheel, controls.in_world);
    shortcuts_update(controls.shortcuts, controls.in_world);
    pages_update(&controls.pages, controls.in_world);
    bool chosen = focus_update(&controls.navigation, controls.in_world);
    wheel_show();
    chosen |= controls.pad_click && !controls.in_world && !focus_active();
    press_button(controls.click || chosen, &clicking, SDL_BUTTON_LEFT);
    press_button(controls.camera, &turning, SDL_BUTTON_RIGHT);
    return DI_OK;
}

static HRESULT WINAPI acquire(IDirectInputDevice8A *device)
{
    HRESULT result = real_acquire(device);
    return device == keyboard && window ? DI_OK : result;
}

static void start_sdl(HWND handle)
{
    pointer_use_window(handle);
    mouse_prepare(handle);
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    gamepad_start();
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        log_line("SDL video: %s", SDL_GetError());
        return;
    }
    SDL_PropertiesID properties = SDL_CreateProperties();
    SDL_SetPointerProperty(properties, SDL_PROP_WINDOW_CREATE_WIN32_HWND_POINTER, handle);
    window = SDL_CreateWindowWithProperties(properties);
    SDL_DestroyProperties(properties);
    if (!window) {
        log_line("SDL cannot use the game's window: %s", SDL_GetError());
        return;
    }
    SDL_HideCursor();
    mouse_use_window(window);
    log_line("SDL reads keyboard and mouse of the game's window (%s)", SDL_GetCurrentVideoDriver());
}

static HRESULT WINAPI cooperate(IDirectInputDevice8A *device, HWND handle, DWORD flags)
{
    HRESULT result = real_cooperate(device, handle, flags);
    if (device != keyboard)
        return result;
    if (!window)
        start_sdl(handle);
    return window ? DI_OK : result;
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

void input_test_key(int code, bool down)
{
    test_keys[controls_scancode(code)] = down;
    test_keys[SDL_SCANCODE_UNKNOWN] = false;
}

void input_test_mouse_button(int button, bool down)
{
    if (button >= FIRST_MOUSE_KEY && button <= LAST_MOUSE_KEY)
        test_keys[MOUSE_KEY + button] = down;
}

static void plug_test_pad(Uint16 vendor, Uint16 product)
{
    SDL_VirtualJoystickDesc description;
    SDL_INIT_INTERFACE(&description);
    description.vendor_id = vendor;
    description.product_id = product;
    description.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    description.naxes = SDL_GAMEPAD_AXIS_COUNT;
    description.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    description.name = "Test controller";
    test_pad = SDL_OpenJoystick(SDL_AttachVirtualJoystick(&description));
    SDL_SetJoystickVirtualAxis(test_pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_JOYSTICK_AXIS_MIN);
    SDL_SetJoystickVirtualAxis(test_pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, SDL_JOYSTICK_AXIS_MIN);
}

bool input_test_controller(const char *family)
{
    static const struct {
        const char *family;
        Uint16 vendor, product;
    } known[] = {{"xbox", 0x045E, 0x0B12}, {"elite", 0x045E, 0x0B22}, {"playstation", 0x054C, 0x0CE6}, {"switch", 0x057E, 0x2009}};
    for (size_t i = 0; i < SDL_arraysize(known); i++) {
        if (strcmp(family, known[i].family))
            continue;
        plug_test_pad(known[i].vendor, known[i].product);
        return test_pad != NULL;
    }
    return false;
}

bool input_test_pad(const char *name, float value)
{
    if (!test_pad)
        plug_test_pad(0, 0);
    SDL_GamepadButton button = SDL_GetGamepadButtonFromString(name);
    SDL_GamepadAxis axis = SDL_GetGamepadAxisFromString(name);
    if (button != SDL_GAMEPAD_BUTTON_INVALID)
        return SDL_SetJoystickVirtualButton(test_pad, button, value != 0.0f);
    return axis != SDL_GAMEPAD_AXIS_INVALID &&
           SDL_SetJoystickVirtualAxis(test_pad, axis, (Sint16)(value * 32767.0f));
}
