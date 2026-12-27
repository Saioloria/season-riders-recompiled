#ifndef SR_GRAPHICS_H
#define SR_GRAPHICS_H

#include <stdbool.h>

unsigned graphics_memory(void);
const char *graphics_name(void);
const char *graphics_driver(void);
bool graphics_has_room(void);

#endif
