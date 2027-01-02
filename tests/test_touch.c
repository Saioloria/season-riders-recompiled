#include <math.h>
#include <stdio.h>

#include "touch.h"

static int failures;

static void expect(const char *what, bool right)
{
    if (right)
        return;
    printf("wrong: %s\n", what);
    failures++;
}

static bool near(float a, float b)
{
    return fabsf(a - b) < 0.001f;
}

static touchpad_t at(float x, float y)
{
    return (touchpad_t){.down = true, .x = x, .y = y};
}

static void move(int side, touchpad_t pad, float *x, float *y)
{
    touch_move(side, &pad, x, y);
}

static void step(int side, touchpad_t pad, int *x, int *y)
{
    touch_step(side, &pad, x, y);
}

static void test_moves(void)
{
    const touchpad_t lifted = {0};
    float x, y;
    move(TOUCH_RIGHT, lifted, &x, &y);
    move(TOUCH_RIGHT, at(0.9f, 0.1f), &x, &y);
    expect("a finger that comes down moves nothing", near(x, 0.0f) && near(y, 0.0f));
    move(TOUCH_RIGHT, at(0.8f, 0.3f), &x, &y);
    expect("a finger moves by its way", near(x, -0.1f) && near(y, 0.2f));
    move(TOUCH_RIGHT, at(0.8005f, 0.3f), &x, &y);
    expect("a trembling finger moves nothing", near(x, 0.0f) && near(y, 0.0f));
    for (int i = 1; i <= 10; i++)
        move(TOUCH_RIGHT, at(0.8f + 0.0005f * (float)i, 0.3f), &x, &y);
    move(TOUCH_RIGHT, at(0.81f, 0.3f), &x, &y);
    expect("a slow finger moves in the end", x > 0.0f);
    touchpad_t pressed = at(0.5f, 0.5f);
    pressed.pressed = true;
    move(TOUCH_RIGHT, pressed, &x, &y);
    expect("pressing moves nothing", near(x, 0.0f) && near(y, 0.0f));
    move(TOUCH_LEFT, at(0.2f, 0.2f), &x, &y);
    expect("the other side begins anew", near(x, 0.0f) && near(y, 0.0f));
    move(TOUCH_RIGHT, at(0.5f, 0.5f), &x, &y);
    touchpad_t leaves = {.x = 0.6f, .y = 0.5f};
    move(TOUCH_RIGHT, leaves, &x, &y);
    expect("the last bit before the finger leaves counts", near(x, 0.1f) && near(y, 0.0f));
    move(TOUCH_RIGHT, leaves, &x, &y);
    expect("nothing moves after that", near(x, 0.0f) && near(y, 0.0f));
    move(TOUCH_RIGHT, at(0.9f, 0.9f), &x, &y);
    leaves.x = leaves.y = 0.0f;
    move(TOUCH_RIGHT, leaves, &x, &y);
    expect("a place that is far off does not count", near(x, 0.0f) && near(y, 0.0f));
    move(TOUCH_RIGHT, at(0.1f, 0.1f), &x, &y);
    expect("a finger put down elsewhere moves nothing", near(x, 0.0f) && near(y, 0.0f));
}

static void test_steps(void)
{
    const touchpad_t lifted = {0};
    int x, y, count = 0;
    step(TOUCH_LEFT, lifted, &x, &y);
    step(TOUCH_LEFT, at(0.5f, 0.2f), &x, &y);
    expect("a touch is no step", !x && !y);
    step(TOUCH_LEFT, at(0.52f, 0.25f), &x, &y);
    expect("a short way is no step", !x && !y);
    step(TOUCH_LEFT, at(0.53f, 0.4f), &x, &y);
    expect("a way down is one step down", !x && y == 1);
    step(TOUCH_LEFT, at(0.53f, 0.4f), &x, &y);
    expect("a finger that rests makes no more steps", !x && !y);
    step(TOUCH_LEFT, at(0.3f, 0.42f), &x, &y);
    expect("a way to the left is one step left", x == -1 && !y);
    step(TOUCH_LEFT, lifted, &x, &y);
    step(TOUCH_LEFT, at(0.5f, 0.05f), &x, &y);
    for (int i = 1; i <= 90; i++) {
        step(TOUCH_LEFT, at(0.5f, 0.05f + 0.01f * (float)i), &x, &y);
        count += y;
    }
    expect("the whole way down is five steps", count == 5);
    step(TOUCH_LEFT, lifted, &x, &y);
    step(TOUCH_LEFT, at(0.5f, 0.9f), &x, &y);
    expect("the next touch begins anew", !x && !y);
    touchpad_t pressed = at(0.5f, 0.6f);
    pressed.pressed = true;
    step(TOUCH_LEFT, pressed, &x, &y);
    expect("pressing is no step", !x && !y);
}

static void test_edges(void)
{
    int x, y;
    touchpad_t pad = at(0.5f, 0.55f);
    touch_edge(&pad, &x, &y);
    expect("the middle has no direction", !x && !y);
    pad = at(0.5f, 0.05f);
    touch_edge(&pad, &x, &y);
    expect("the upper edge is up", !x && y == -1);
    pad = at(0.95f, 0.6f);
    touch_edge(&pad, &x, &y);
    expect("the right edge is right", x == 1 && !y);
}

static bool press(int side, float x, float pressure, bool click)
{
    touchpad_t pad = at(x, 0.5f);
    pad.pressure = pressure;
    return touch_press(side, &pad, click, 0.01f);
}

static void test_presses(void)
{
    const touchpad_t lifted = {0};
    expect("before the first click no light press counts", !press(TOUCH_RIGHT, 0.5f, 0.3f, false));
    expect("a click counts", press(TOUCH_RIGHT, 0.5f, 0.4f, true));
    expect("it lasts while the pad gives way", press(TOUCH_RIGHT, 0.5f, 0.3f, true));
    expect("a light finger ends it", !press(TOUCH_RIGHT, 0.5f, 0.05f, false));
    expect("half of a click is enough afterwards", press(TOUCH_RIGHT, 0.5f, 0.22f, false));
    expect("a little less still counts", press(TOUCH_RIGHT, 0.5f, 0.17f, false));
    expect("much less does not", !press(TOUCH_RIGHT, 0.5f, 0.1f, false));
    for (int i = 1; i <= 10; i++)
        expect("a finger on its way presses nothing", !press(TOUCH_RIGHT, 0.5f + 0.03f * (float)i, 0.25f, i > 5));
    expect("nor does it when it stops and the pad is still down", !press(TOUCH_RIGHT, 0.8f, 0.25f, true));
    for (int i = 0; i < 30; i++)
        press(TOUCH_RIGHT, 0.8f, 0.05f, false);
    expect("a finger that rests can press again", press(TOUCH_RIGHT, 0.8f, 0.25f, false));
    expect("a lifted finger presses nothing", !touch_press(TOUCH_RIGHT, &lifted, false, 0.01f));
    expect("each side learns for itself", !press(TOUCH_LEFT, 0.5f, 0.25f, false));
}

int main(void)
{
    test_moves();
    test_steps();
    test_edges();
    test_presses();
    printf("%d failures\n", failures);
    return failures;
}
