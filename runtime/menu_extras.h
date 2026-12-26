#ifndef SR_MENU_EXTRAS_H
#define SR_MENU_EXTRAS_H

#include <stdbool.h>
#include <stdint.h>

void menu_extras_update(bool in_world);
void menu_extras_command(uint32_t object, const char *command);

#endif
