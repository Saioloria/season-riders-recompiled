#ifndef SR_DISPLAY_H
#define SR_DISPLAY_H

#include <stdbool.h>
#include <windows.h>

HWND WINAPI display_create_window(DWORD extended, LPCSTR name, LPCSTR title, DWORD style, int x, int y, int width,
                                  int height, HWND parent, HMENU menu, HINSTANCE instance, LPVOID data);
bool display_is_fullscreen(void);
void display_ask(bool fullscreen);
void display_picture_changed(void);
void display_follow_settings(void);
void display_ask_size(int width, int height);
void display_update(bool toggle_key);
float display_scale(void);
float display_wanted_scale(void);
float display_text_factor(void);
void display_bars(int width, int height, RECT *picture);
bool display_to_picture(float x, float y, int width, int height, float scale, POINT *point);
bool display_keep_in_picture(POINT *point);
void display_to_window(POINT point, int width, int height, float scale, float *x, float *y);
void display_area(RECT *area);
HWND display_window(void);
BOOL WINAPI display_client_area(HWND window, RECT *area);
LPARAM display_scaled(LPARAM size);

#endif
