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

static void expect_keys(const char *what, bool keys_in_menu)
{
    if (pad_state.by_keys == keys_in_menu)
        return;
    printf("%s: the keys %s in use\n", what, pad_state.by_keys ? "are" : "are not");
    failures++;
}

static void expect_pointer(const char *what, bool pointer)
{
    if (pad_state.by_pointer == pointer)
        return;
    printf("%s: the pointer %s\n", what, pad_state.by_pointer ? "counts" : "does not count");
    failures++;
}

static void expect_double(const char *what, bool doubled, bool wanted)
{
    if (doubled == wanted)
        return;
    printf("%s: %s as a double\n", what, doubled ? "counts" : "does not count");
    failures++;
}

static void expect_kept(const char *what, bool kept, bool wanted)
{
    if (kept == wanted)
        return;
    printf("%s: the pointer is %s\n", what, kept ? "kept" : "free");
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

    pad_state = (pad_state_t){0};
    device_menu_keys(70000);
    device_mouse(70005, 100, 100);
    device_mouse(70100, 101, 100);
    expect("keys in a menu", false);
    expect_keys("keys in a menu beside a mouse that rests", true);
    device_mouse(70200, 140, 100);
    expect_keys("a mouse moved after the keys", false);
    device_menu_keys(71000);
    device_pad_touched(71100);
    expect("a controller touched after the keys", true);
    expect_keys("a controller touched after the keys", false);
    device_menu_keys(71200);
    expect_keys("keys while the controller is still in use", false);

    start(80000);
    memset(keys, 0, sizeof keys);
    keys[KEY_W] = true;
    device_keys(81000, keys);
    device_mouse(81010, 100, 100);
    device_mouse(81500, 101, 100);
    device_pad_touched(82000);
    expect_pointer("a controller after a key beside a mouse that rests", false);

    start(90000);
    device_mouse(91000, 100, 100);
    device_mouse(91100, 140, 100);
    device_pad_touched(92000);
    expect_pointer("a controller after a moved mouse", true);

    start(100000);
    device_mouse(101000, 100, 100);
    device_mouse(101100, 140, 100);
    keys[KEY_W] = true;
    device_keys(102000, keys);
    device_keys(102100, keys);
    device_pad_touched(103000);
    expect_pointer("a controller after a moved mouse and then a key", false);

    start(110000);
    device_mouse(111000, 100, 100);
    device_mouse(111100, 140, 100);
    keys[ENTER] = true;
    device_keys(112000, keys);
    device_menu_keys(112000);
    expect_pointer("keys in a menu after a moved mouse", true);

    start(120000);
    memset(keys, 0, sizeof keys);
    keys[ENTER] = true;
    device_keys(120100, keys);
    expect_double("a key pressed together with the controller", device_ignores(ENTER), true);
    keys[ENTER] = false;
    device_keys(120500, keys);
    keys[ENTER] = true;
    device_keys(120600, keys);
    expect_double("a key pressed later", device_ignores(ENTER), false);
    device_pad_touched(121000);
    expect_double("a mouse button together with the controller", device_drops_click(121100, 1, true, false), true);
    expect_double("the same button let go", device_drops_click(122000, 1, false, false), true);
    expect_double("a mouse button pressed later", device_drops_click(122100, 1, true, false), false);
    device_drops_click(122200, 1, false, false);
    device_returned(130000);
    expect_double("the click that brings the window back", device_drops_click(130020, 1, true, false), true);
    expect_double("the same button let go", device_drops_click(130100, 1, false, false), true);
    expect_double("the next click", device_drops_click(130600, 1, true, false), false);
    device_drops_click(130700, 1, false, false);

    start(140000);
    expect_kept("while the controller is used", device_keeps_pointer(140100), true);
    expect_kept("shortly after", device_keeps_pointer(141000), true);
    expect_kept("when the controller rests", device_keeps_pointer(142000), false);
    device_mouse_by_program(141900, 300, 100);
    device_mouse_by_program(142100, 400, 100);
    device_mouse_by_program(142300, 500, 100);
    expect("a pointer that another program moves", true);
    device_mouse(143000, 500, 100);
    device_mouse(143100, 530, 100);
    expect("a real mouse right after it", false);
    device_pad_touched(150000);
    expect_double("a click of another program", device_drops_click(152000, 1, true, true), true);
    expect_double("let go", device_drops_click(152100, 1, false, true), true);
    device_mouse_button(150400);
    expect_kept("as soon as the mouse is used", device_keeps_pointer(150400), false);
    return failures;
}
