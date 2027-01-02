#include "gamepad.h"

#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

#include "log.h"
#include "options.h"
#include "settings.h"

#ifdef SR_PORTABLE
#define FIRST_EVENT SDL_EVENT_JOYSTICK_AXIS_MOTION
#define LAST_EVENT (SDL_EVENT_FINGER_DOWN - 1)
#else
#define FIRST_EVENT SDL_EVENT_FIRST
#define LAST_EVENT SDL_EVENT_LAST
#endif
#define PADS 8
#define AXIS_PRESSED 0.4f
#define SWIPED 0.03f
#define GENTLE 0.5f
#define FEATURE_REPORT 64
#define AGAIN 1000

typedef struct {
    const char *name;
    int button;
    int axis;
    int sign;
} input_t;

bool gamepad_vibration = true;
static bool lost;

static const input_t inputs[] = {
    {"", 0, 0, 0},
    {"south", SDL_GAMEPAD_BUTTON_SOUTH, 0, 0},
    {"east", SDL_GAMEPAD_BUTTON_EAST, 0, 0},
    {"west", SDL_GAMEPAD_BUTTON_WEST, 0, 0},
    {"north", SDL_GAMEPAD_BUTTON_NORTH, 0, 0},
    {"back", SDL_GAMEPAD_BUTTON_BACK, 0, 0},
    {"start", SDL_GAMEPAD_BUTTON_START, 0, 0},
    {"left_stick", SDL_GAMEPAD_BUTTON_LEFT_STICK, 0, 0},
    {"right_stick", SDL_GAMEPAD_BUTTON_RIGHT_STICK, 0, 0},
    {"left_shoulder", SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, 0, 0},
    {"right_shoulder", SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, 0, 0},
    {"dpad_up", SDL_GAMEPAD_BUTTON_DPAD_UP, 0, 0},
    {"dpad_down", SDL_GAMEPAD_BUTTON_DPAD_DOWN, 0, 0},
    {"dpad_left", SDL_GAMEPAD_BUTTON_DPAD_LEFT, 0, 0},
    {"dpad_right", SDL_GAMEPAD_BUTTON_DPAD_RIGHT, 0, 0},
    {"touchpad", SDL_GAMEPAD_BUTTON_TOUCHPAD, 0, 0},
    {"left_back_1", SDL_GAMEPAD_BUTTON_LEFT_PADDLE1, 0, 0},
    {"left_back_2", SDL_GAMEPAD_BUTTON_LEFT_PADDLE2, 0, 0},
    {"right_back_1", SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1, 0, 0},
    {"right_back_2", SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2, 0, 0},
    {"left_trigger", 0, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 1},
    {"right_trigger", 0, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 1},
};

static SDL_Gamepad *pads[PADS];
static bool started, swiped[PADS];
static touchpad_t fingers[TOUCH_SIDES];
static int latest;

static void open_pads(void)
{
    int count = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    for (int i = 0; ids && i < count; i++) {
        int free_slot = -1;
        if (SDL_GetGamepadFromID(ids[i]) || (options.seconds && !SDL_IsJoystickVirtual(ids[i])))
            continue;
        for (int k = PADS - 1; k >= 0; k--)
            if (!pads[k])
                free_slot = k;
        if (free_slot < 0)
            break;
        pads[free_slot] = SDL_OpenGamepad(ids[i]);
        if (pads[free_slot])
            log_line("controller: %s, type %s", SDL_GetGamepadName(pads[free_slot]),
                     SDL_GetGamepadStringForType(SDL_GetGamepadType(pads[free_slot])));
        else
            log_line("controller does not open: %s", SDL_GetError());
    }
    SDL_free(ids);
}

void gamepad_start(void)
{
    SDL_SetHint(SDL_HINT_JOYSTICK_THREAD, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    started = SDL_InitSubSystem(SDL_INIT_GAMEPAD);
    if (!started)
        log_line("no controllers: %s", SDL_GetError());
}

bool gamepad_lost(void)
{
    bool now = lost;
    lost = false;
    return now;
}

static bool has_touchpads(SDL_Gamepad *pad)
{
    return pad && SDL_GetNumGamepadTouchpads(pad) >= TOUCH_SIDES;
}

static touchpad_t finger_on(SDL_Gamepad *pad, int side)
{
    static const SDL_GamepadButton clicks[TOUCH_SIDES] = {SDL_GAMEPAD_BUTTON_TOUCHPAD, SDL_GAMEPAD_BUTTON_MISC2};
    touchpad_t found = {.x = 0.5f, .y = 0.5f};
    float x, y, pressure;
    if (SDL_GetGamepadTouchpadFinger(pad, side, 0, &found.down, &x, &y, &pressure)) {
        found.pressure = found.down ? pressure : 0.0f;
        found.x = x;
        found.y = y;
    }
    found.pressed = SDL_GetGamepadButton(pad, clicks[side]);
    return found;
}

static void press_fingers(void)
{
    static Uint64 last;
    Uint64 now = SDL_GetTicksNS();
    float seconds = SDL_clamp((float)(now - last) / 1e9f, 0.001f, 0.1f);
    last = now;
    for (int side = 0; side < TOUCH_SIDES; side++) {
        touchpad_t found = {0};
        for (int i = 0; i < PADS && !found.down && !found.pressed; i++)
            if (has_touchpads(pads[i]))
                found = finger_on(pads[i], side);
        found.pressed = touch_press(side, &found, found.pressed, seconds);
        fingers[side] = found;
    }
}

static void watch_fingers(void)
{
    static touchpad_t start[PADS][TOUCH_SIDES];
    for (int i = 0; i < PADS; i++) {
        swiped[i] = false;
        for (int side = 0; has_touchpads(pads[i]) && side < TOUCH_SIDES; side++) {
            touchpad_t now = finger_on(pads[i], side), *from = &start[i][side];
            if (!now.down || !from->down)
                *from = now;
            float across = now.x - from->x, down = now.y - from->y;
            swiped[i] |= SDL_sqrtf(across * across + down * down) > SWIPED;
        }
    }
}

bool gamepad_has_touchpads(void)
{
    for (int i = 0; i < PADS; i++)
        if (has_touchpads(pads[i]))
            return true;
    return false;
}

void gamepad_touchpad(int side, touchpad_t *touchpad)
{
    *touchpad = fingers[side];
}

void gamepad_update(void)
{
    SDL_Event events[32];
    int count;
    if (!started)
        return;
    SDL_UpdateGamepads();
    do {
        count = SDL_PeepEvents(events, SDL_arraysize(events), SDL_GETEVENT, FIRST_EVENT, LAST_EVENT);
    } while (count == SDL_arraysize(events));
    for (int i = 0; i < PADS; i++) {
        if (pads[i] && !SDL_GamepadConnected(pads[i])) {
            log_line("controller unplugged");
            SDL_CloseGamepad(pads[i]);
            pads[i] = NULL;
            lost = true;
        }
    }
    open_pads();
    watch_fingers();
    press_fingers();
    for (int i = 0; i < PADS; i++)
        lost &= !pads[i];
}

int gamepad_input(const char *name)
{
    for (int i = 1; i < (int)SDL_arraysize(inputs); i++)
        if (!strcmp(name, inputs[i].name))
            return i;
    return 0;
}

const char *gamepad_input_name(int input)
{
    return inputs[input].name;
}

const char *gamepad_family(void)
{
    if (settings.look != LOOK_AUTOMATIC)
        return settings_looks[settings.look];
    for (int k = 0; k < PADS; k++) {
        int i = (latest + k) % PADS;
        if (!pads[i])
            continue;
        switch (SDL_GetGamepadType(pads[i])) {
        case SDL_GAMEPAD_TYPE_PS3:
        case SDL_GAMEPAD_TYPE_PS4:
        case SDL_GAMEPAD_TYPE_PS5:
            return "playstation";
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
            return "switch";
        case SDL_GAMEPAD_TYPE_STEAM:
            return "steam";
        default:
            return "xbox";
        }
    }
    return "xbox";
}

static float axis(SDL_Gamepad *pad, int number)
{
    return SDL_clamp((float)SDL_GetGamepadAxis(pad, (SDL_GamepadAxis)number) / 32767.0f, -1.0f, 1.0f);
}

bool gamepad_pressed(int input)
{
    const input_t *entry = &inputs[input];
    for (int i = 0; i < PADS; i++) {
        if (!pads[i] || (entry->button == SDL_GAMEPAD_BUTTON_TOUCHPAD && has_touchpads(pads[i])))
            continue;
        if (entry->sign ? axis(pads[i], entry->axis) * (float)entry->sign > AXIS_PRESSED
                        : SDL_GetGamepadButton(pads[i], (SDL_GamepadButton)entry->button))
            return true;
    }
    return false;
}

static bool is_pushed(SDL_Gamepad *pad, int horizontal, int vertical)
{
    float x = axis(pad, horizontal), y = axis(pad, vertical);
    return SDL_sqrtf(x * x + y * y) > settings_dead_zone();
}

static bool is_touched(int number)
{
    SDL_Gamepad *pad = pads[number];
    int buttons = has_touchpads(pad) ? SDL_GAMEPAD_BUTTON_MISC3 : SDL_GAMEPAD_BUTTON_COUNT;
    for (int button = 0; button < buttons; button++)
        if (SDL_GetGamepadButton(pad, (SDL_GamepadButton)button))
            return true;
    bool pressed = has_touchpads(pad) && (fingers[TOUCH_LEFT].pressed || fingers[TOUCH_RIGHT].pressed);
    return pressed || swiped[number] || is_pushed(pad, SDL_GAMEPAD_AXIS_LEFTX, SDL_GAMEPAD_AXIS_LEFTY) || is_pushed(pad, SDL_GAMEPAD_AXIS_RIGHTX, SDL_GAMEPAD_AXIS_RIGHTY) ||
           axis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > AXIS_PRESSED || axis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > AXIS_PRESSED;
}

int gamepad_pressed_input(void)
{
    for (int i = 1; i < (int)SDL_arraysize(inputs); i++)
        if (gamepad_pressed(i))
            return i;
    return 0;
}

bool gamepad_touched(void)
{
    if (pads[latest] && is_touched(latest))
        return true;
    for (int i = 0; i < PADS; i++) {
        if (!pads[i] || !is_touched(i))
            continue;
        latest = i;
        return true;
    }
    return false;
}

void gamepad_stick(bool right, float *x, float *y)
{
    float dead = settings_dead_zone();
    int horizontal = right ? SDL_GAMEPAD_AXIS_RIGHTX : SDL_GAMEPAD_AXIS_LEFTX;
    int vertical = right ? SDL_GAMEPAD_AXIS_RIGHTY : SDL_GAMEPAD_AXIS_LEFTY;
    *x = *y = 0.0f;
    for (int i = 0; i < PADS; i++) {
        if (!pads[i])
            continue;
        float dx = axis(pads[i], horizontal), dy = axis(pads[i], vertical);
        float length = SDL_sqrtf(dx * dx + dy * dy);
        if (length <= dead)
            continue;
        float scale = SDL_min((length - dead) / (1.0f - dead), 1.0f) / length;
        *x = dx * scale;
        *y = dy * scale;
        return;
    }
}

static void feel_again(void)
{
    gamepad_haptics(true);
}

void gamepad_haptics(bool on)
{
    static bool off, asked;
    static Uint64 said;
    static const Uint8 report = 1, set_settings = 0x87, length = 3, haptics_enabled = 70;
    Uint64 now = SDL_GetTicks();
    if (on ? !off : off && now - said < AGAIN)
        return;
    const Uint8 data[FEATURE_REPORT] = {report, set_settings, length, haptics_enabled, on};
    for (int i = 0; i < PADS; i++)
        if (has_touchpads(pads[i]) && SDL_GetGamepadType(pads[i]) == SDL_GAMEPAD_TYPE_STEAM && !SDL_SendGamepadEffect(pads[i], data, sizeof data) && !asked)
            log_line("the touchpads cannot be kept still: %s", SDL_GetError());
    if (!asked)
        atexit(feel_again);
    asked = true;
    off = !on;
    said = now;
}

void gamepad_vibrate(float low, float high, unsigned milliseconds)
{
    static bool told;
    if (!gamepad_vibration)
        return;
    if (options.seconds)
        log_line("vibration: %.2f %.2f for %u ms", low, high, milliseconds);
    for (int i = 0; i < PADS; i++) {
        float part = pads[i] && SDL_GetGamepadType(pads[i]) == SDL_GAMEPAD_TYPE_STEAM ? GENTLE : 1.0f;
        if (!pads[i] || SDL_RumbleGamepad(pads[i], (Uint16)(low * part * 65535.0f), (Uint16)(high * part * 65535.0f), milliseconds) || told)
            continue;
        log_line("the controller does not vibrate: %s", SDL_GetError());
        told = true;
    }
}
