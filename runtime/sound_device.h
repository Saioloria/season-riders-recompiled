#ifndef SR_SOUND_DEVICE_H
#define SR_SOUND_DEVICE_H

#include <stdbool.h>

struct IDirectSound8;

bool sound_device_create(struct IDirectSound8 **sound);
void sound_device_report(void);
void sound_device_knock(int volume);

#endif
