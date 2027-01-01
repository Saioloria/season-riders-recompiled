#ifndef SR_FOCUS_H
#define SR_FOCUS_H

#include <stdbool.h>
#include <stdint.h>

#define FOCUS_OTHER "west"

typedef struct {
    int x, y;
    bool confirm, cancel, change, done, other, holds_cancel, holds_key;
    float scroll;
} navigation_t;

bool focus_active(void);
const char *focus_chosen(void);
bool focus_takes_click(void);
bool focus_fills_screen(void);
bool focus_at_edge(void);
bool focus_wants_text(void);
bool focus_shows_world(void);
int focus_count_rows(uint32_t list);
void focus_choose(const char *name);
void focus_open_menu(void);
void focus_menu_key(bool down, bool in_world);
bool focus_update(const navigation_t *navigation, bool in_world);

#endif
