#ifndef SR_LAUNCHER_MENU_H
#define SR_LAUNCHER_MENU_H

#include <stdbool.h>

typedef enum { PAGE_MAIN, PAGE_SAVES, PAGE_DISC, PAGE_SOURCE, PAGE_QUIT, PAGE_CRASH, PAGE_SETTINGS } page_t;
typedef enum { MENU_NOTHING, MENU_PLAY, MENU_WINDOW, MENU_UPDATE, MENU_QUIT } menu_action_t;

bool menu_start(void);
page_t menu_page(void);
void menu_open(page_t page);
void menu_choose(int game);
void menu_say(const char *text, const char *name);
void menu_take_source(const char *path);
void menu_work_ended(bool ok);
int menu_row(void);
menu_action_t menu_draw(float seconds, float opacity);

#endif
