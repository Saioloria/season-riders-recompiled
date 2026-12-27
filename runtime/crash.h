#ifndef SR_CRASH_H
#define SR_CRASH_H

#include <windows.h>

#define CRASH_FOLDER "Crash reports"

LONG WINAPI crash_filter(EXCEPTION_POINTERS *exception);
void crash_report(const char *what, const EXCEPTION_POINTERS *exception);
void crash_note_card(const char *name, unsigned megabytes);

#endif
