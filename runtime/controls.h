#ifndef SR_CONTROLS_H
#define SR_CONTROLS_H

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t keys[256];
    float pointer_x;
    float pointer_y;
    bool click;
    bool camera;
} controls_state_t;

void controls_load(void);
void controls_read(const bool *pressed, bool focused, controls_state_t *state);
SDL_Scancode controls_scancode(int directinput_code);

#endif
