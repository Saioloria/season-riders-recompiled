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
    static const float real[] = {0.03f, 0.06f, 0.11f, 0.17f, 0.24f, 0.36f, 0.29f, 0.17f, 0.11f};
    const touchpad_t lifted = {0};
    for (int i = 0; i < 20; i++)
        expect("a finger that swipes presses nothing", !press(TOUCH_RIGHT, 0.01f * (float)i, 0.1f, false));
    for (int i = 0; i < 30; i++)
        press(TOUCH_RIGHT, 0.8f, 0.03f, false);
    for (int i = 0; i < 9; i++)
        expect("a press counts from its first third until it is nearly over", press(TOUCH_RIGHT, 0.8f, real[i], false) == (i > 1));
    expect("then it is over", !press(TOUCH_RIGHT, 0.8f, 0.04f, false));
    expect("a very light press of a resting finger counts", press(TOUCH_RIGHT, 0.8f, 0.09f, false));
    press(TOUCH_RIGHT, 0.8f, 0.03f, false);
    expect("the button of the pad always counts", press(TOUCH_RIGHT, 0.8f, 0.0f, true));
    expect("until it comes up", !press(TOUCH_RIGHT, 0.8f, 0.0f, false));
    for (int i = 0; i < 10; i++)
        expect("a hard finger on its way presses nothing", !press(TOUCH_LEFT, 0.06f * (float)i, i < 3 ? 0.03f : 0.2f, false));
    bool rests = false;
    for (int i = 0; i < 30; i++)
        rests = press(TOUCH_LEFT, 0.6f, 0.2f, false);
    expect("it does as soon as it rests", rests);
    expect("a lifted finger presses nothing", !touch_press(TOUCH_LEFT, &lifted, false, 0.01f));
}

static void test_glide(void)
{
    static const float real[] = {0.0361f, 0.0100f, 0.0099f, 0.0332f, 0.0f, 0.0439f, 0.0577f, 0.0325f};
    float sum = 0.0f, way = 0.0f, last = 0.0f, rough = 0.0f, smooth = 0.0f;
    int after = 0;
    for (int i = 0; i < 40; i++) {
        float x = i < 8 ? real[i] : 0.0f, y = 0.0f;
        rough += i && i < 8 ? fabsf(x - real[i - 1]) : 0.0f;
        way += x;
        touch_glide(0.005f, &x, &y);
        smooth += i && i < 8 ? fabsf(x - last) : 0.0f;
        last = x;
        sum += x;
        after += i >= 8 && x != 0.0f;
    }
    expect("the whole way arrives", near(sum, way));
    expect("the steps are more even", smooth < rough * 0.5f);
    expect("it ends within a tenth of a second", after < 20);
    float x = 0.1f, y = 0.1f;
    touch_glide(0.1f, &x, &y);
    expect("a slow computer gets it at once", near(x, 0.1f) && near(y, 0.1f));
}

int main(void)
{
    test_moves();
    test_steps();
    test_edges();
    test_presses();
    test_glide();
    printf("%d failures\n", failures);
    return failures;
}
