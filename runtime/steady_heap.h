#ifndef SR_STEADY_HEAP_H
#define SR_STEADY_HEAP_H

#include <stdint.h>

void steady_heap_install(void);
uint8_t *steady_heap_start(void);
uint8_t *steady_heap_end(void);

#endif
