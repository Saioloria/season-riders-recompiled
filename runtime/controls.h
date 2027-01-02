#ifndef SR_CONTROLS_H
#define SR_CONTROLS_H

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stdint.h>

#include "focus.h"
#include "pages.h"
#include "wheel.h"

#define MOUSE_KEY 480
#define FIRST_MOUSE_KEY 3
#define LAST_MOUSE_KEY 5

typedef enum { CONTROL_CLICK, CONTROL_CANCEL, CONTROL_PREVIOUS, CONTROL_NEXT, CONTROL_WINDOWS, CONTROL_MENU, CONTROL_WHEEL, CONTROL_FASTER, CONTROL_SLOWER, CONTROL_SPRINT, CONTROL_BEHIND, CONTROL_MAP } control_t;

#define SHORTCUTS 13

typedef struct {
    uint8_t keys[256];
    bool click, pad_click;
    bool camera;
    bool in_world, menu;
    navigation_t navigation;
    page_buttons_t pages;
    wheel_input_t wheel;
    bool shortcuts[SHORTCUTS];
} controls_state_t;

bool controls_folder(char *folder, size_t size);
void controls_load(void);
void controls_save(void);
const char *controls_key_name(const char *name);
const char *controls_button_name(const char *name);
const char *controls_key_picture(const char *name);
const char *controls_usual_key_name(const char *name);
bool controls_use_key(int key);
bool controls_are_usual(bool controller);
void controls_make_usual(bool controller);
bool controls_extras_are_usual(void);
void controls_make_extras_usual(void);
const char *controls_taken_by(const char *name, int input);
const char *controls_free_button(void);
void controls_change(const char *name, SDL_Scancode key, int input);
void controls_read(const bool *pressed, bool focused, controls_state_t *state);
const char *controls_input(control_t control);
SDL_Scancode controls_scancode(int directinput_code);

#endif
