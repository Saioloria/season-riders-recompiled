#ifndef SR_UNICODE_H
#define SR_UNICODE_H

#include <stdint.h>

uint32_t unicode_wide(const char *from, int size, uint16_t *to, uint32_t room);
uint32_t unicode_narrow(const uint16_t *from, int size, char *to, uint32_t room);

#endif
