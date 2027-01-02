#ifndef SR_MOUSE_H
#define SR_MOUSE_H

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <windows.h>

void mouse_prepare(HWND window);
void mouse_use_window(SDL_Window *window);
SDL_Window *mouse_window(void);
void mouse_keep(bool inside);
bool mouse_is_moved_by_program(void);
void mouse_press(int button, bool down);
bool mouse_place(POINT *client, bool *inside);
void mouse_warp(POINT client);
bool mouse_hold(float *x, float *y);
bool mouse_let_go(void);
void mouse_swiped(bool scrolls, float *x, float *y);
void mouse_test_swipe(int x, int y);
void mouse_hide(bool hidden);
SDL_MouseButtonFlags mouse_buttons(void);

#endif
