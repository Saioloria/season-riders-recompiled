#ifndef SR_GAMEPAD_H
#define SR_GAMEPAD_H

#include <stdbool.h>

extern bool gamepad_vibration;

void gamepad_start(void);
void gamepad_update(void);
bool gamepad_lost(void);
int gamepad_input(const char *name);
bool gamepad_pressed(int input);
bool gamepad_touched(void);
int gamepad_pressed_input(void);
const char *gamepad_input_name(int input);
const char *gamepad_family(void);
void gamepad_stick(bool right, float *x, float *y);
void gamepad_vibrate(float low, float high, unsigned milliseconds);

#endif
