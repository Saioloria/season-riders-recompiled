#ifndef SR_LAUNCHER_BOOK_H
#define SR_LAUNCHER_BOOK_H

#include "menu.h"

void book_open(void);
bool book_waits(void);
bool book_back(void);
void book_turn(int by);
menu_action_t book_draw(float seconds);
void book_follow(void);

#endif
