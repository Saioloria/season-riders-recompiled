#ifndef SR_OBJECTS_H
#define SR_OBJECTS_H

#include <stdint.h>

#include "guest.h"

void objects_register(void);
uint32_t objects_table(guest_kind_t kind);
void guest_object_gone(void *object);

#endif
