#include "touch.h"

#include <math.h>

#define TREMBLES 0.002f
#define GLIDE 40.0f
#define ARRIVED 0.002f
#define LEAVES 0.25f
#define STEP 0.17f
#define MIDDLE 0.18f
#define LIGHT_PRESS 0.08f
#define PRESS 0.13f
#define STILL_PRESSED 0.05f
#define RESTS 0.4f
#define SLOW 1.0f
#define LANDS 1.5f
#define GLANCE 0.05f

static int sign_of(float value)
{
    return (value > 0.0f) - (value < 0.0f);
}

void touch_move(int side, const touchpad_t *pad, float *x, float *y)
{
    static touchpad_t last[TOUCH_SIDES];
    touchpad_t *from = &last[side];
    *x = *y = 0.0f;
    if (from->down && !pad->pressed) {
        float across = pad->x - from->x, down = pad->y - from->y, way = hypotf(across, down);
        if (pad->down && way < TREMBLES)
            return;
        if (!pad->down && way > LEAVES)
            across = down = 0.0f;
        *x = across;
        *y = down;
    }
    *from = *pad;
}

static float glide(float seconds, float *rest, float more)
{
    *rest += more;
    float part = fabsf(*rest) < ARRIVED ? 1.0f : fminf(seconds * GLIDE, 1.0f), way = *rest * part;
    *rest -= way;
    return way;
}

void touch_glide(float seconds, float *x, float *y)
{
    static float rest_x, rest_y;
    *x = glide(seconds, &rest_x, *x);
    *y = glide(seconds, &rest_y, *y);
}

void touch_step(int side, const touchpad_t *pad, int *x, int *y)
{
    static touchpad_t start[TOUCH_SIDES];
    touchpad_t *from = &start[side];
    *x = *y = 0;
    if (!pad->down || !from->down || pad->pressed) {
        *from = *pad;
        return;
    }
    float across = pad->x - from->x, down = pad->y - from->y;
    if (fmaxf(fabsf(across), fabsf(down)) < STEP)
        return;
    if (fabsf(across) > fabsf(down)) {
        *x = sign_of(across);
        from->x += STEP * (float)*x;
        from->y = pad->y;
    } else {
        *y = sign_of(down);
        from->y += STEP * (float)*y;
        from->x = pad->x;
    }
}

bool touch_press(int side, const touchpad_t *pad, bool click, float seconds)
{
    static struct {
        touchpad_t last;
        float speed;
        bool counts;
    } sides[TOUCH_SIDES];
    bool both = pad->down && sides[side].last.down, before = sides[side].counts;
    float way = both ? hypotf(pad->x - sides[side].last.x, pad->y - sides[side].last.y) : 0.0f;
    sides[side].speed = both ? sides[side].speed + (way / seconds - sides[side].speed) * fminf(seconds / GLANCE, 1.0f) : LANDS;
    sides[side].last = *pad;
    bool down = click || (pad->down && pad->pressure > (before ? STILL_PRESSED : sides[side].speed < RESTS ? LIGHT_PRESS : PRESS));
    sides[side].counts = down && (before || sides[side].speed < SLOW);
    return sides[side].counts;
}

void touch_edge(const touchpad_t *pad, int *x, int *y)
{
    float across = pad->x - 0.5f, down = pad->y - 0.5f;
    *x = *y = 0;
    if (hypotf(across, down) < MIDDLE)
        return;
    if (fabsf(across) > fabsf(down))
        *x = sign_of(across);
    else
        *y = sign_of(down);
}
