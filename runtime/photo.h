#ifndef SR_PHOTO_H
#define SR_PHOTO_H

#include <stdbool.h>
#include <stdint.h>

void photo_ask(bool only_world);
bool photo_hides(void);
bool photo_is_due(void);
bool photo_take(const uint8_t *pixels, int pitch, int width, int height);
void photo_frame(void);

#endif
