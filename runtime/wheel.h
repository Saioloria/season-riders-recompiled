#ifndef SR_WHEEL_H
#define SR_WHEEL_H

#include <stdbool.h>

typedef struct {
    bool held, cancel;
    float x, y;
} wheel_input_t;

int wheel_direction(float x, float y);
bool wheel_open(void);
void wheel_update(const wheel_input_t *input, bool in_world);
void wheel_show(void);
void wheel_say_saved(void);

#endif
