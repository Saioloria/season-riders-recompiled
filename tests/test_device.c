#include <stdio.h>
#include <string.h>

#include "device.h"
#include "engine_info.h"
#include "pad_state.h"

#define ENTER 40
#define KEY_W 26

const engine_info_t engine_info = {0};
pad_state_t pad_state;

static bool keys[DEVICE_KEYS];
static int failures;

static void expect(const char *what, bool controller)
{
    if (pad_state.in_use == controller)
        return;
    printf("%s: the %s is in use\n", what, pad_state.in_use ? "controller" : "mouse or keyboard");
    failures++;
}

static void start(uint32_t now)
{
    memset(keys, 0, sizeof keys);
    device_keys(now, keys);
    device_pad_touched(now);
    device_mouse(now, 100, 100);
}

int main(void)
{
    start(10000);
    expect("a touched controller", true);
    for (uint32_t i = 0; i < 400; i++)
        device_mouse(10000 + i * 5, 100 + (long)(i % 2), 100);
    expect("a trembling mouse", true);

    start(20000);
    device_mouse(20100, 300, 100);
    expect("a mouse moved by the controller itself", true);

    start(30000);
    device_mouse(31000, 100, 100);
    device_mouse(31100, 130, 100);
    expect("a moved mouse", false);

    start(40000);
    keys[ENTER] = true;
    device_keys(40010, keys);
    device_keys(40600, keys);
    expect("a key pressed together with the controller", true);
    keys[ENTER] = false;
    device_keys(40610, keys);
    keys[ENTER] = true;
    device_keys(40620, keys);
    expect("the same key pressed again", false);

    start(50000);
    keys[KEY_W] = true;
    device_keys(50500, keys);
    expect("a key pressed later", false);

    start(60000);
    device_mouse_button(60100);
    expect("a mouse button pressed together with the controller", true);
    device_mouse_button(60500);
    expect("a mouse button pressed later", false);
    return failures;
}
