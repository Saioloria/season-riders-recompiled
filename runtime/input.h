#ifndef SR_INPUT_H
#define SR_INPUT_H

#include <stdbool.h>
#include <windows.h>

HRESULT WINAPI input_create(HINSTANCE instance, DWORD version, const GUID *interface_id, void **input, void *outer);
BOOL WINAPI input_cursor(POINT *point);
BOOL WINAPI input_set_cursor(int x, int y);
void input_test_key(int code, bool down);
void input_test_mouse(int x, int y);
bool input_test_pad(const char *name, float value);

#endif
