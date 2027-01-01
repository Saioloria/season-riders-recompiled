#ifndef SR_INTERACT_H
#define SR_INTERACT_H

#include <stdbool.h>

bool interact_update(bool confirm);
bool interact_reaches(void);
bool interact_shows_far(void);
bool interact_competes(void);
void interact_stop(void);

#endif
