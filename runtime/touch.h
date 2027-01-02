#ifndef SR_TOUCH_H
#define SR_TOUCH_H

#include <stdbool.h>

enum { TOUCH_LEFT, TOUCH_RIGHT, TOUCH_SIDES };

typedef struct {
    bool down, pressed;
    float x, y, pressure;
} touchpad_t;

void touch_move(int side, const touchpad_t *pad, float *x, float *y);
void touch_glide(float seconds, float *x, float *y);
void touch_step(int side, const touchpad_t *pad, int *x, int *y);
bool touch_press(int side, const touchpad_t *pad, bool click, float seconds);
void touch_edge(const touchpad_t *pad, int *x, int *y);

#endif
