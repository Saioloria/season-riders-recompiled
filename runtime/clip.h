#ifndef SR_CLIP_H
#define SR_CLIP_H

#include <stdbool.h>
#include <stdint.h>

#define CLIP_RATE 60
#define CLIP_PICTURES 240

void clip_begin(void);
bool clip_runs(void);
bool clip_shrink(unsigned *width, unsigned *height);
bool clip_add(const char *path, const uint8_t *pixels, int pitch, int width, int height);
bool clip_end(void);

#endif
