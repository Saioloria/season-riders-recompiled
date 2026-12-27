#ifndef SR_CRASH_H
#define SR_CRASH_H

#define CRASH_FOLDER "Crash reports"

void crash_watch(void);
void crash_report(const char *what);
void crash_note_card(const char *name, unsigned megabytes);

#endif
