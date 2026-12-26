#ifndef SR_LAUNCHER_UI_H
#define SR_LAUNCHER_UI_H

#include <SDL3/SDL.h>
#include <stdbool.h>

typedef enum { DEVICE_MOUSE, DEVICE_KEYBOARD, DEVICE_PAD } device_t;
typedef enum { LAYER_ROOM, LAYER_PANEL, LAYERS } layer_t;

typedef struct {
    SDL_FPoint pointer;
    bool clicked, held, woken;
    int x, y, turn, wheel;
    bool confirm, back, previous, next;
    SDL_Scancode key;
    int pad;
    device_t device;
} input_t;

extern input_t input;

void ui_begin(layer_t layer, float seconds);
void ui_end(void);
bool ui_target(int id, SDL_FRect area, bool pointed);
bool ui_button(int id, SDL_FRect area);
bool ui_here(int id);
int ui_focused(void);
int ui_change(int id);
float ui_warmth(int id);
void ui_focus(layer_t layer, int id);
bool ui_over(SDL_FRect area);
SDL_FRect ui_frame(float *strength);
bool ui_shows_button(const char **picture);

#endif
