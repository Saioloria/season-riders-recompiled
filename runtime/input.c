#include "input.h"

#include <SDL3/SDL.h>
#include <string.h>

#include "bar.h"
#include "controls.h"
#include "device.h"
#include "direct3d.h"
#include "display.h"
#include "dock.h"
#include "engine.h"
#include "game_fixes.h"
#include "figure.h"
#include "film.h"
#include "focus.h"
#include "font_pictures.h"
#include "gamepad.h"
#include "log.h"
#include "menu_extras.h"
#include "mouse.h"
#include "options.h"
#include "pad_state.h"
#include "pages.h"
#include "pointer.h"
#include "saving.h"
#include "settings_menu.h"
#include "shortcuts.h"
#include "start.h"
#include "touch.h"
#include "view.h"
#include "window.h"

#define VALVE 0x28DE
#define TOUCHES 0.1f
#define NAME_PAGE "/Menu/NewGameMenu"
#define NAME_PART NAME_PAGE "/Selections"
#define NAME_FIELD NAME_PART "/PlayerNameEdit"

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
    for (int i = 0; !options.simulated && i <= LAST_MOUSE_KEY - FIRST_MOUSE_KEY; i++)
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

static bool is_shown(const char *path)
{
    uint32_t object = engine_find(path);
    return object && view_active(object) && view_visible(object);
}

static void follow_name_field(void)
{
    bool wanted = is_shown(NAME_PAGE) && is_shown(NAME_PART) && is_shown(NAME_FIELD);
    if (!window || wanted == SDL_TextInputActive(window))
        return;
    bool done = wanted ? SDL_StartTextInput(window) : SDL_StopTextInput(window);
    log_line("text input: %s%s", wanted ? "on" : "off", done ? "" : ", failed");
}

static void take_captured(bool *pressed)
{
    static bool taken[SDL_SCANCODE_COUNT];
    bool waits = settings_menu_waits();
    if (waits && pointer_focused())
        settings_menu_capture(pressed);
    for (int i = 0; i < SDL_SCANCODE_COUNT; i++) {
        taken[i] = pressed[i] && (waits || taken[i]);
        pressed[i] = pressed[i] && !taken[i];
    }
}

static void watch_logos(const bool *pressed, controls_state_t *controls)
{
    const navigation_t *navigation = &controls->navigation;
    bool key = pointer_focused() && (pressed[SDL_SCANCODE_SPACE] || pressed[SDL_SCANCODE_RETURN] || pressed[SDL_SCANCODE_ESCAPE]);
    if (!start_shows_logos())
        return;
    if (key || navigation->confirm || navigation->cancel || controls->menu)
        start_end_logos();
    controls->navigation = (navigation_t){0};
    controls->menu = controls->pad_click = false;
}

void input_read(DWORD size, void *data)
{
    static bool clicking, turning;
    static bool pressed[SDL_SCANCODE_COUNT];
    controls_state_t controls;
    direct3d_keep_hooks();
    engine_run_queue();
    game_fixes_update();
    pointer_check_buttons();
    follow_name_field();
    read_keyboard(pressed);
    settings_menu_update();
    font_pictures_update();
    take_captured(pressed);
    bool alt = pressed[SDL_SCANCODE_LALT] || pressed[SDL_SCANCODE_RALT];
    bool switches = (alt && pressed[SDL_SCANCODE_RETURN]) || (!HAS_DOCK && pressed[SDL_SCANCODE_F11] && !controls_use_key(SDL_SCANCODE_F11));
    display_update(pointer_focused() && switches);
    controls_read(pressed, pointer_focused(), &controls);
    mouse_keep(!options.original && pointer_focused() && device_keeps_pointer((uint32_t)film_ticks()));
    watch_logos(pressed, &controls);
    if (window)
        memset(data, 0, size);
    for (DWORD i = 0; i < min(size, sizeof controls.keys); i++)
        ((BYTE *)data)[i] |= controls.keys[i];
    if (gamepad_lost() && pad_state.in_use) {
        pad_state.in_use = false;
        if (controls.in_world && !options.original && !pages_open() && !focus_fills_screen())
            focus_open_menu();
    }
    menu_extras_update(controls.in_world);
    saving_update(controls.in_world);
    start_update(controls.in_world);
    figure_update();
    if (settings_menu_waits())
        controls.navigation = (navigation_t){0};
    focus_menu_key(controls.menu && !settings_menu_waits(), controls.in_world);
    wheel_update(&controls.wheel, controls.in_world);
    shortcuts_update(controls.shortcuts, controls.in_world);
    pages_update(&controls.pages, controls.in_world);
    bool chosen = focus_update(&controls.navigation, controls.in_world);
    wheel_show();
    bar_update(controls.in_world);
    chosen |= controls.pad_click && !controls.in_world && !focus_active();
    press_button(controls.click || chosen, &clicking, SDL_BUTTON_LEFT);
    press_button(controls.camera, &turning, SDL_BUTTON_RIGHT);
}

bool input_open(HWND handle)
{
    if (window)
        return true;
    pointer_use_window(handle);
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    gamepad_start();
    window = window_of(handle);
    if (!window)
        return false;
    SDL_HideCursor();
    mouse_use_window(window);
    log_line("SDL reads keyboard and mouse of the game's window (%s)", SDL_GetCurrentVideoDriver());
    return true;
}

bool input_is_open(void)
{
    return window != NULL;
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
    SDL_VirtualJoystickTouchpadDesc touchpads[TOUCH_SIDES] = {{1}, {1}};
    description.naxes = SDL_GAMEPAD_AXIS_COUNT;
    if (vendor == VALVE) {
        description.ntouchpads = TOUCH_SIDES;
        description.touchpads = touchpads;
    }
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
    } known[] = {{"xbox", 0x045E, 0x0B12}, {"elite", 0x045E, 0x0B22}, {"playstation", 0x054C, 0x0CE6}, {"switch", 0x057E, 0x2009}, {"steam", VALVE, 0x1302}};
    if (!strcmp(family, "off")) {
        SDL_JoystickID id = test_pad ? SDL_GetJoystickID(test_pad) : 0;
        SDL_CloseJoystick(test_pad);
        test_pad = NULL;
        return id && SDL_DetachVirtualJoystick(id);
    }
    for (size_t i = 0; i < SDL_arraysize(known); i++) {
        if (strcmp(family, known[i].family))
            continue;
        plug_test_pad(known[i].vendor, known[i].product);
        return test_pad != NULL;
    }
    return false;
}

bool input_test_finger(const char *place)
{
    char side[8] = "";
    static float x[TOUCH_SIDES], y[TOUCH_SIDES];
    float pressure = TOUCHES, across, along;
    bool down = SDL_sscanf(place, "%7s %f %f %f", side, &across, &along, &pressure) >= 3;
    int number = side[0] == 'r';
    x[number] = down ? across : x[number];
    y[number] = down ? along : y[number];
    return test_pad && SDL_SetJoystickVirtualTouchpad(test_pad, number, 0, down, x[number], y[number], down ? pressure : 0.0f);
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
