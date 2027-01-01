#ifndef SR_LAUNCHER_BOOK_H
#define SR_LAUNCHER_BOOK_H

#include "menu.h"

const char *book_first_pack(int number);
void book_open(void);
void book_add_dropped(const char *const *files, int count);
void book_add_pack(const char *const *files, int count);
bool book_waits(void);
bool book_back(void);
void book_turn(int by);
menu_action_t book_draw(float seconds);
void book_follow(void);

#endif
