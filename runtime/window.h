#ifndef SR_WINDOW_H
#define SR_WINDOW_H

#include <SDL3/SDL.h>
#include <windows.h>

SDL_Window *window_of(HWND handle);
void window_test_mouse(UINT message, WPARAM wide);
void window_test_title(void);
void window_test_behind(bool behind);

#endif
