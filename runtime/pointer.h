#ifndef SR_POINTER_H
#define SR_POINTER_H

#include <stdbool.h>
#include <windows.h>

void pointer_use_window(HWND window);
bool pointer_focused(void);
bool pointer_gives_way(void);
void pointer_aim(float x, float y);
HWND pointer_window(void);
void pointer_camera(bool held);
void pointer_check_buttons(void);
void pointer_forget(void);
BOOL WINAPI pointer_get(POINT *point);
BOOL WINAPI pointer_set(int x, int y);
bool pointer_right_button(void);
void pointer_test_right(bool down);
void pointer_test_place(int x, int y);
void pointer_test_move(int x, int y);
void pointer_test_focus(bool focused);
void pointer_test_tremble(bool trembles);
void pointer_report(void);

#endif
