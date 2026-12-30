#ifndef SR_PROFILE_H
#define SR_PROFILE_H

#include <windows.h>

extern unsigned long profile_thread;

void profile_start(HANDLE thread);
void profile_report(void);

#endif
