#ifndef SR_INPUT_H
#define SR_INPUT_H

#include <stdbool.h>

#if defined(_WIN32) || defined(SR_PORTABLE)
#include <windows.h>

HRESULT WINAPI input_create(HINSTANCE instance, DWORD version, const GUID *interface_id, void **input, void *outer);
bool input_open(HWND window);
bool input_is_open(void);
void input_read(DWORD size, void *keys);
#endif

void input_test_key(int code, bool down);
void input_test_mouse_button(int button, bool down);
bool input_test_pad(const char *name, float value);
bool input_test_controller(const char *family);
bool input_test_finger(int side, bool down, float x, float y);

#endif
