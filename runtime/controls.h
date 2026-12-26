#ifndef SR_CONTROLS_H
#define SR_CONTROLS_H

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stdint.h>

#include "focus.h"

typedef enum { CONTROL_CLICK, CONTROL_CANCEL } control_t;

typedef struct {
    uint8_t keys[256];
    bool click, pad_click;
    bool camera;
    bool in_world, menu;
    navigation_t navigation;
} controls_state_t;

void controls_load(void);
void controls_read(const bool *pressed, bool focused, controls_state_t *state);
const char *controls_input(control_t control);
SDL_Scancode controls_scancode(int directinput_code);

#endif
