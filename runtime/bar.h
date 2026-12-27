#ifndef SR_BAR_H
#define SR_BAR_H

#include <stdbool.h>
#include <stdint.h>

void bar_update(bool in_world);
void bar_turn(void);
bool bar_replaces(uint32_t entry);
float bar_level_bottom(void);

#endif
