#ifndef SR_SHORTCUTS_H
#define SR_SHORTCUTS_H

#include <stdbool.h>

#include "controls.h"

void shortcuts_turn_mood(void);
void shortcuts_update(const bool pressed[SHORTCUTS], bool in_world);

#endif
