#include "device.h"

#include <stdlib.h>

#include "log.h"
#include "pad_state.h"

#define QUIET 250
#define WINDOW 300
#define DISTANCE 12

static uint32_t touched, rest_since;
static long rest_x, rest_y;
static bool ignored[DEVICE_KEYS];

static bool is_quiet(uint32_t now)
{
    return now - touched < QUIET;
}

void device_pad_touched(uint32_t now)
{
    touched = now;
    if (!pad_state.in_use)
        log_line("in use: controller");
    pad_state.in_use = true;
    pad_state.by_keys = false;
}

void device_menu_keys(uint32_t now)
{
    if (pad_state.in_use || pad_state.by_keys)
        return;
    log_line("in use: keys in a menu");
    pad_state.by_keys = true;
    rest_since = now - WINDOW - 1;
}

void device_keys(uint32_t now, const bool *pressed)
{
    for (int i = 0; i < DEVICE_KEYS; i++) {
        ignored[i] = pressed[i] && (ignored[i] || (pad_state.in_use && is_quiet(now)));
        if (!pressed[i] || ignored[i] || !pad_state.in_use)
            continue;
        log_line("in use: keyboard, key %d", i);
        pad_state.in_use = false;
    }
}

void device_mouse(uint32_t now, long x, long y)
{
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

void device_mouse_button(uint32_t now)
{
    if (!pad_state.in_use || is_quiet(now))
        return;
    log_line("in use: mouse button");
    pad_state.in_use = false;
}
