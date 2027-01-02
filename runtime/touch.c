#include "touch.h"

#include <math.h>

#define TREMBLES 0.002f
#define STEP 0.17f
#define MIDDLE 0.18f

static int sign_of(float value)
{
    return (value > 0.0f) - (value < 0.0f);
}

void touch_move(int side, const touchpad_t *pad, float *x, float *y)
{
    static touchpad_t last[TOUCH_SIDES];
    touchpad_t *from = &last[side];
    *x = *y = 0.0f;
    if (pad->down && from->down && !pad->pressed) {
        float across = pad->x - from->x, down = pad->y - from->y;
        if (hypotf(across, down) < TREMBLES)
            return;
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
