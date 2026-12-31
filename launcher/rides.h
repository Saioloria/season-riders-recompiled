#ifndef SR_LAUNCHER_RIDES_H
#define SR_LAUNCHER_RIDES_H

#include <stdbool.h>

#include "gl.h"
#include "settings.h"

bool rides_open(play_way_t way, const char *path, int count, int rate);
void rides_close(void);
void rides_update(float seconds, play_way_t right, bool stands);
const texture_t *rides_picture(play_way_t way);
play_way_t rides_right(void);
float rides_brightness(void);

#endif
