#ifndef SR_CRASH_H
#define SR_CRASH_H

#define CRASH_FOLDER "Crash reports"

#if defined(_WIN32) || defined(SR_GAME_ELSEWHERE)
#include <windows.h>

LONG WINAPI crash_filter(EXCEPTION_POINTERS *exception);
void crash_report(const char *what, const EXCEPTION_POINTERS *exception);
void crash_note_card(const char *name, unsigned megabytes);
#endif

#endif
