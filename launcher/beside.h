#ifndef SR_LAUNCHER_BESIDE_H
#define SR_LAUNCHER_BESIDE_H

#include <stdbool.h>
#include <stddef.h>

#define BESIDE_FOLDER "Season Riders Files"

bool beside_start(const char *root);
bool beside_is_possible(void);
bool beside_is_used(void);
bool beside_is_on(void);
bool beside_turn(bool on);
bool beside_other_saves(char *place, size_t size);

#endif
