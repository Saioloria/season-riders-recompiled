#include "events.h"

#include "controls.h"
#include "device.h"
#include "dock.h"
#include "draw.h"
#include "gamepad.h"
#include "options.h"
#include "pad_state.h"
#include "touch.h"
#include "ui.h"

#define STICK 0.55f
#define REPEAT_FIRST 380
#define REPEAT_NEXT 120

static bool key_counts(SDL_Scancode key)
{
    bool pressed[DEVICE_KEYS] = {0};
    pressed[key] = true;
    device_keys((uint32_t)SDL_GetTicks(), pressed);
    return !pad_state.in_use;
}

static void forget_keys(void)
{
    static const bool nothing[DEVICE_KEYS] = {0};
    device_keys((uint32_t)SDL_GetTicks(), nothing);
}

static void take_typing(const SDL_KeyboardEvent *key)
{
    input.device = DEVICE_KEYBOARD;
    switch (key->scancode) {
    case SDL_SCANCODE_UP: input.y = -1; break;
    case SDL_SCANCODE_DOWN: case SDL_SCANCODE_TAB: input.y = 1; break;
    case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: input.confirm = !key->repeat; break;
    case SDL_SCANCODE_ESCAPE: input.back = !key->repeat; break;
    case SDL_SCANCODE_BACKSPACE: input.erase = true; break;
    default: break;
    }
}

static void take_key(const SDL_KeyboardEvent *key, asked_t *asked)
{
    if (!key_counts(key->scancode))
        return;
    if (key->scancode == SDL_SCANCODE_F && key->mod & (HAS_DOCK ? SDL_KMOD_GUI : SDL_KMOD_CTRL)) {
        input.search = !key->repeat;
        return;
    }
    if (ui_typing) {
        take_typing(key);
        return;
    }
    bool enter = key->scancode == SDL_SCANCODE_RETURN || key->scancode == SDL_SCANCODE_KP_ENTER;
    if ((enter && key->mod & SDL_KMOD_ALT) || key->scancode == SDL_SCANCODE_F11) {
        asked->window |= !key->repeat;
        return;
    }
    if (!key->repeat)
        input.key = key->scancode;
    input.device = DEVICE_KEYBOARD;
    switch (key->scancode) {
    case SDL_SCANCODE_UP: case SDL_SCANCODE_W: input.y = -1; break;
    case SDL_SCANCODE_DOWN: case SDL_SCANCODE_S: input.y = 1; break;
    case SDL_SCANCODE_LEFT: case SDL_SCANCODE_A: input.x = -1; break;
    case SDL_SCANCODE_RIGHT: case SDL_SCANCODE_D: input.x = 1; break;
    case SDL_SCANCODE_TAB: input.y = key->mod & SDL_KMOD_SHIFT ? -1 : 1; break;
    case SDL_SCANCODE_Q: case SDL_SCANCODE_PAGEUP: input.previous = !key->repeat; break;
    case SDL_SCANCODE_E: case SDL_SCANCODE_PAGEDOWN: input.next = !key->repeat; break;
    case SDL_SCANCODE_P: input.stand = !key->repeat; break;
    case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: case SDL_SCANCODE_SPACE: input.confirm = !key->repeat; break;
    case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_BACKSPACE: input.back = !key->repeat; break;
    default: break;
    }
}

static void take_mouse(SDL_Window *window, const SDL_Event *event, SDL_FRect area)
{
    float density = SDL_GetWindowPixelDensity(window);
    if (event->type == SDL_EVENT_MOUSE_MOTION) {
        input.pointer.x = (event->motion.x * density - area.x) / area.w * STAGE_WIDTH;
        input.pointer.y = (event->motion.y * density - area.y) / area.h * STAGE_HEIGHT;
        device_mouse((uint32_t)SDL_GetTicks(), (long)event->motion.x, (long)event->motion.y);
        if (!pad_state.in_use && (input.device == DEVICE_MOUSE || SDL_fabsf(event->motion.xrel) + SDL_fabsf(event->motion.yrel) > 2.0f)) {
            input.device = DEVICE_MOUSE;
            input.moved = true;
        }
    } else if (event->type == SDL_EVENT_MOUSE_WHEEL) {
        input.wheel += event->wheel.y;
        input.device = DEVICE_MOUSE;
    } else if (event->button.button == SDL_BUTTON_LEFT) {
        if (event->button.down)
            device_mouse_button((uint32_t)SDL_GetTicks());
        if (pad_state.in_use)
            return;
        input.clicked |= event->button.down;
        input.held = event->button.down;
        input.device = DEVICE_MOUSE;
    } else if (event->button.down && event->button.button == SDL_BUTTON_RIGHT) {
        input.back = true;
    } else if (event->button.down) {
        input.key = (SDL_Scancode)(MOUSE_KEY + (event->button.button == SDL_BUTTON_MIDDLE ? FIRST_MOUSE_KEY : event->button.button));
    }
}

static int direction(float stick, const char *less, const char *more)
{
    int pad = gamepad_pressed(gamepad_input(more)) - gamepad_pressed(gamepad_input(less));
    return pad ? pad : (stick > STICK) - (stick < -STICK);
}

static bool take_touch(void)
{
    static bool was_pressed;
    touchpad_t left, right;
    int x, y, edge_x = 0, edge_y = 0;
    gamepad_touchpad(TOUCH_LEFT, &left);
    gamepad_touchpad(TOUCH_RIGHT, &right);
    touch_step(TOUCH_LEFT, &left, &x, &y);
    if (left.pressed && !was_pressed)
        touch_edge(&left, &edge_x, &edge_y);
    was_pressed = left.pressed;
    input.x = x ? x : edge_x ? edge_x : input.x;
    input.y = y ? y : edge_y ? edge_y : input.y;
    return right.pressed;
}

static void take_pad(void)
{
    static const char *const names[] = {"south", "east", "left_shoulder", "right_shoulder", "north"};
    static bool held[SDL_arraysize(names)];
    static int last_x, last_y;
    static Uint64 again;
    bool *const actions[] = {&input.confirm, &input.back, &input.previous, &input.next, &input.stand};
    float stick_x, stick_y;
    Uint64 now = SDL_GetTicks();
    gamepad_update();
    if (gamepad_touched()) {
        device_pad_touched((uint32_t)SDL_GetTicks());
        input.device = DEVICE_PAD;
    }
    gamepad_stick(false, &stick_x, &stick_y);
    int x = direction(stick_x, "dpad_left", "dpad_right"), y = direction(stick_y, "dpad_up", "dpad_down");
    if (y)
        x = 0;
    if (x != last_x || y != last_y || ((x || y) && now >= again)) {
        again = now + (x == last_x && y == last_y ? REPEAT_NEXT : REPEAT_FIRST);
        input.x = x ? x : input.x;
        input.y = y ? y : input.y;
    }
    last_x = x;
    last_y = y;
    bool pressed = take_touch();
    for (size_t i = 0; i < SDL_arraysize(names); i++) {
        bool down = gamepad_pressed(gamepad_input(names[i])) || (!i && pressed);
        *actions[i] |= down && !held[i];
        held[i] = down;
    }
}

static char dropped[DROPPED_FILES][1024];
static int dropped_count;
static bool hovers;

bool events_drop_hovers(void)
{
    return hovers;
}

int events_dropped(const char *files[DROPPED_FILES])
{
    for (int i = 0; i < dropped_count; i++)
        files[i] = dropped[i];
    return dropped_count;
}

static void take_drop(const SDL_DropEvent *drop, asked_t *asked)
{
    if (drop->type == SDL_EVENT_DROP_BEGIN)
        dropped_count = 0;
    else if (drop->type == SDL_EVENT_DROP_FILE && drop->data && dropped_count < DROPPED_FILES)
        SDL_strlcpy(dropped[dropped_count++], drop->data, sizeof dropped[0]);
    hovers = drop->type != SDL_EVENT_DROP_COMPLETE;
    asked->dropped |= !hovers && dropped_count;
}

void events_take(SDL_Window *window, SDL_FRect area, asked_t *asked)
{
    const input_t before = input;
    SDL_Event event;
    if (ui_typing != SDL_TextInputActive(window))
        ui_typing ? SDL_StartTextInput(window) : SDL_StopTextInput(window);
    input = (input_t){.pointer = before.pointer, .held = before.held, .device = before.device};
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
            asked->quit = true;
        else if (event.type == SDL_EVENT_KEY_DOWN)
            take_key(&event.key, asked);
        else if (event.type == SDL_EVENT_TEXT_INPUT && ui_typing)
            SDL_strlcat(input.text, event.text.text, sizeof input.text);
        else if (event.type == SDL_EVENT_KEY_UP)
            forget_keys();
        else if (event.type == SDL_EVENT_MOUSE_MOTION || event.type == SDL_EVENT_MOUSE_WHEEL ||
                 event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_UP)
            take_mouse(window, &event, area);
        else if (event.type >= SDL_EVENT_DROP_FILE && event.type <= SDL_EVENT_DROP_POSITION)
            take_drop(&event.drop, asked);
    }
    if (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS || options.seconds)
        take_pad();
}
