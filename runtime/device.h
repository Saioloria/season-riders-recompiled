#ifndef SR_DEVICE_H
#define SR_DEVICE_H

#include <stdbool.h>
#include <stdint.h>

#define DEVICE_KEYS 512

void device_pad_touched(uint32_t now);
void device_menu_keys(uint32_t now);
void device_keys(uint32_t now, const bool *pressed);
void device_mouse(uint32_t now, long x, long y);
void device_mouse_by_program(uint32_t now, long x, long y);
void device_mouse_button(uint32_t now);
bool device_ignores(int key);
void device_returned(uint32_t now);
bool device_keeps_pointer(uint32_t now);
bool device_drops_click(uint32_t now, int button, bool down, bool by_program);

#endif
