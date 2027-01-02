#ifndef SR_PAGES_H
#define SR_PAGES_H

#include <stdbool.h>
#include <stdint.h>

#define PAGE_WINDOWS 2

typedef struct {
    bool map, windows, previous, next;
} page_buttons_t;

void pages_update(const page_buttons_t *buttons, bool in_world);
void pages_show(int number);
bool pages_open(void);
bool pages_any_window(void);
bool pages_show_map(void);
bool pages_open_with(const char *button);
bool pages_change_to(const char *button);
bool pages_settled(void);
int pages_windows(uint32_t *windows);
bool pages_with_items(void);
bool pages_can_turn(void);
void pages_close(void);

#endif
