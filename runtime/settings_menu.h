#ifndef SR_SETTINGS_MENU_H
#define SR_SETTINGS_MENU_H

#include <stdbool.h>
#include <stdint.h>

void settings_menu_update(void);
bool settings_menu_open(void);
void settings_menu_wake(void);
void settings_menu_rest(void);
bool settings_menu_waits(void);
void settings_menu_capture(const bool *pressed);
void settings_menu_command(const char *command);
bool settings_menu_has_value(const char *row);
bool settings_menu_is_fixed(const char *row);
bool settings_menu_change(const char *row, int step);
void settings_menu_back(void);
const char *settings_menu_button(const char *row);
const char *settings_menu_last_row(void);

#endif
