#ifndef SR_LAUNCHER_COLUMN_H
#define SR_LAUNCHER_COLUMN_H

#include "menu.h"

#define COLUMN_LEFT 912.0f
#define COLUMN_WIDTH 336.0f

typedef enum { ENTRY_FIRST = 1, ENTRY_SAVES, ENTRY_DISC, ENTRY_SETTINGS, ENTRY_QUIT, ENTRY_BACK, ENTRY_UPDATE, ENTRY_NEW, ENTRY_OTHERS } entry_t;

void column_look_for_drives(void);
void column_import(const char *const *files, int count);
void column_export(const char *wanted);
menu_action_t column_draw(page_t page, int *row);

#endif
