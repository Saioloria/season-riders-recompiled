#ifndef SR_KNOCK_H
#define SR_KNOCK_H

#include <stdint.h>

#define KNOCK_RATE 44100
#define KNOCK_SAMPLES 15435

void knock_fill(int16_t samples[KNOCK_SAMPLES]);

#endif
