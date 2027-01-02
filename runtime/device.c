#include "device.h"

#include <stdlib.h>

#include "log.h"
#include "pad_state.h"

#define QUIET 250
#define KEEPS 1500
#define RETURNS 300
#define WINDOW 300
#define DISTANCE 12

static uint32_t touched, rest_since;
static long rest_x, rest_y;
static bool ignored[DEVICE_KEYS], held[DEVICE_KEYS];
static uint32_t pointed, pressed_last, pressed_before;
static long seen_x, seen_y, anchor_x, anchor_y;

static uint32_t returned;
static bool has_returned;

static bool is_quiet(uint32_t now)
{
    return now - touched < QUIET;
}

static void note_press(uint32_t now)
{
    if (now == pressed_last)
        return;
    pressed_before = pressed_last;
    pressed_last = now;
    anchor_x = seen_x;
    anchor_y = seen_y;
}

static void note_pointer(uint32_t now, long x, long y)
{
    seen_x = x;
    seen_y = y;
    bool moved = labs(x - anchor_x) >= DISTANCE || labs(y - anchor_y) >= DISTANCE;
    if (!moved && !is_quiet(now))
        return;
    anchor_x = x;
    anchor_y = y;
    if (!is_quiet(now))
        pointed = now;
}

void device_pad_touched(uint32_t now)
{
    touched = now;
    note_press(now);
    if (!pad_state.in_use) {
        pad_state.by_pointer = pointed > pressed_before;
        log_line("in use: controller");
    }
    pad_state.in_use = true;
    pad_state.by_keys = false;
}

void device_menu_keys(uint32_t now)
{
    if (pad_state.in_use || pad_state.by_keys)
        return;
    log_line("in use: keys in a menu");
    pad_state.by_pointer = pointed > pressed_before;
    pad_state.by_keys = true;
    rest_since = now - WINDOW - 1;
}

void device_keys(uint32_t now, const bool *pressed)
{
    for (int i = 0; i < DEVICE_KEYS; i++) {
        if (pressed[i] && !held[i])
            note_press(now);
        held[i] = pressed[i];
        ignored[i] = pressed[i] && (ignored[i] || (pad_state.in_use && is_quiet(now)));
        if (!pressed[i] || ignored[i] || !pad_state.in_use)
            continue;
        log_line("in use: keyboard, key %d", i);
        pad_state.in_use = false;
    }
}

void device_mouse(uint32_t now, long x, long y)
{
    note_pointer(now, x, y);
    if (!pad_state.in_use && !pad_state.by_keys)
        return;
    if (is_quiet(now) || now - rest_since > WINDOW) {
        rest_x = x;
        rest_y = y;
        rest_since = now;
        return;
    }
    if (labs(x - rest_x) < DISTANCE && labs(y - rest_y) < DISTANCE)
        return;
    log_line("in use: mouse, moved by %ld %ld", x - rest_x, y - rest_y);
    pad_state.in_use = pad_state.by_keys = false;
}

void device_mouse_by_program(uint32_t now, long x, long y)
{
    seen_x = anchor_x = rest_x = x;
    seen_y = anchor_y = rest_y = y;
    rest_since = now;
    if (!pad_state.in_use)
        device_mouse(now, x, y);
}

bool device_ignores(int key)
{
    return ignored[key];
}

bool device_keeps_pointer(uint32_t now)
{
    return pad_state.in_use && now - touched < KEEPS;
}

void device_returned(uint32_t now)
{
    returned = now;
    has_returned = true;
}

bool device_drops_click(uint32_t now, int button, bool down, bool by_program)
{
    static uint32_t doubled;
    uint32_t bit = 1u << (button & 31);
    bool before = (doubled & bit) != 0;
    if (down && ((pad_state.in_use && (by_program || is_quiet(now))) || (has_returned && now - returned < RETURNS)))
        doubled |= bit;
    else
        doubled &= ~bit;
    return before || (doubled & bit);
}

void device_mouse_button(uint32_t now)
{
    if (!pad_state.in_use || is_quiet(now))
        return;
    log_line("in use: mouse button");
    pad_state.in_use = false;
}
