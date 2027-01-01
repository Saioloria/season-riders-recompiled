#ifndef SR_LAUNCHER_UI_H
#define SR_LAUNCHER_UI_H

#include <SDL3/SDL.h>
#include <stdbool.h>

typedef enum { DEVICE_MOUSE, DEVICE_KEYBOARD, DEVICE_PAD } device_t;
typedef enum { LIST_COLUMN, LIST_TABS, LIST_ROWS, LIST_BOX, LISTS } list_t;

typedef struct {
    SDL_FPoint pointer;
    bool moved, clicked, held;
    int x, y;
    float wheel;
    bool confirm, back, previous, next, stand;
    SDL_Scancode key;
    char text[32];
    bool erase, search;
    device_t device;
} input_t;

extern input_t input;
extern bool ui_typing;

void ui_begin(float seconds, bool calm);
void ui_end(void);
float ui_list(list_t list, SDL_FRect view, bool points);
void ui_list_end(float height);
bool ui_item(int id, SDL_FRect area);
bool ui_cell(int id, SDL_FRect area, int column);
bool ui_over(SDL_FRect area);
bool ui_chosen(int id);
bool ui_pointed(int id);
float ui_warmth(int id);
int ui_change(int id);
void ui_focus(list_t list, int id);
void ui_follow(list_t list, int id);
int ui_focused(list_t list);
void ui_activate(list_t list);
list_t ui_active(void);
void ui_explained(float bottom);
float ui_scrolled(list_t list, float *part);

#endif
