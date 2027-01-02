#include "touch.h"

#include <math.h>

#define TREMBLES 0.002f
#define LEAVES 0.25f
#define STEP 0.17f
#define MIDDLE 0.18f
#define LEARNS 0.3f
#define LIGHT 0.5f
#define LIGHTER 0.35f
#define RESTS 0.5f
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

static bool is_down(const touchpad_t *pad, bool click, bool before, float *firmest)
{
    if (click && !before && pad->pressure > 0.0f)
        *firmest += (pad->pressure - *firmest) * (*firmest > 0.0f ? LEARNS : 1.0f);
    return click || (pad->down && *firmest > 0.0f && pad->pressure > *firmest * (before ? LIGHTER : LIGHT));
}

bool touch_press(int side, const touchpad_t *pad, bool click, float seconds)
{
    static struct {
        touchpad_t last;
        float firmest, speed;
        bool down, counts;
    } sides[TOUCH_SIDES];
    bool before = sides[side].down, both = pad->down && sides[side].last.down;
    float way = both ? hypotf(pad->x - sides[side].last.x, pad->y - sides[side].last.y) : 0.0f;
    sides[side].speed = both ? sides[side].speed + (way / seconds - sides[side].speed) * fminf(seconds / GLANCE, 1.0f) : 0.0f;
    sides[side].last = *pad;
    sides[side].down = is_down(pad, click, before, &sides[side].firmest);
    sides[side].counts = sides[side].down && (before ? sides[side].counts : sides[side].speed < RESTS);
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
