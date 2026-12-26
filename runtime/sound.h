#ifndef SR_SOUND_H
#define SR_SOUND_H

#include <windows.h>

HRESULT WINAPI sound_create(const GUID *device, void **sound, void *outer);
void sound_report(void);

#endif
