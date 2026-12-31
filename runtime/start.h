#ifndef SR_START_H
#define SR_START_H

#include <stdbool.h>

void start_update(bool in_world);
void start_skip_logos(void);
bool start_shows_logos(void);
bool start_end_logos(void);
bool start_in_game(void);
bool start_is_new(void);
bool start_asks_name(void);

#endif
