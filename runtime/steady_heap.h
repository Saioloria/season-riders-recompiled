#ifndef SR_STEADY_HEAP_H
#define SR_STEADY_HEAP_H

#include <stdbool.h>
#include <stdint.h>

void steady_heap_install(void);
void steady_heap_hold(bool on);
uint8_t *steady_heap_start(void);
uint8_t *steady_heap_end(void);

#endif
