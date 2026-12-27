#ifndef SR_MACHINE_H
#define SR_MACHINE_H

#include <stdbool.h>
#include <stdint.h>

bool machine_hide(int *code);
bool machine_reserve(void);
const char *machine_load(void);
bool machine_run(void);
uint32_t machine_stamp(void);

#endif
