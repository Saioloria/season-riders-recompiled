#ifndef SR_MOUSE_H
#define SR_MOUSE_H

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <windows.h>

void mouse_prepare(HWND window);
void mouse_use_window(SDL_Window *window);
SDL_Window *mouse_window(void);
void mouse_press(int button, bool down);
bool mouse_place(POINT *client, bool *inside);
void mouse_warp(POINT client);
SDL_MouseButtonFlags mouse_buttons(void);

#endif
