#ifndef SR_FOCUS_H
#define SR_FOCUS_H

#include <stdbool.h>

typedef struct {
    int x, y;
    bool confirm, cancel;
    float scroll;
} navigation_t;

bool focus_active(void);
void focus_test_choose(const char *name);
void focus_menu_key(bool down, bool in_world);
bool focus_update(const navigation_t *navigation, bool in_world);

#endif
