#ifndef SR_LAUNCHER_WINDOW_H
#define SR_LAUNCHER_WINDOW_H

#include "draw.h"

int window_good_width(int smallest, int largest);
SDL_Window *window_open(const char *title, int width, SDL_WindowFlags flags);
void window_show_as(SDL_Window *window, int display);
void window_set_icon(SDL_Window *window);
void window_prepare_pointer(void);
SDL_Surface *window_pointer_picture(SDL_Surface *picture, int size, float density);
void window_set_pointer(SDL_Window *window, float scale);
SDL_FRect window_stage(int width, int height);
bool window_wants_calm(void);
float window_steady(SDL_Window *window, float seconds);
void window_save_picture(int width, int height, const char *path);
bool window_show_outside(const char *url);

#endif
