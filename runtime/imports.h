#ifndef SR_IMPORTS_H
#define SR_IMPORTS_H

#include <stdbool.h>
#include <stdint.h>

void imports_install(void);
bool imports_are_quick(uint32_t address);

#endif
