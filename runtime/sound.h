#ifndef SR_SOUND_H
#define SR_SOUND_H

#include <windows.h>

HRESULT WINAPI sound_create(const GUID *device, void **sound, void *outer);
LONG sound_loudness(int level, LONG volume);
void sound_settings_changed(void);
void sound_try_effects(void);
void sound_report(void);

#endif
