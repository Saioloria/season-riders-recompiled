#ifndef SR_LOG_H
#define SR_LOG_H

#include <stdbool.h>

#define LOG_KEPT 80

bool log_open(const char *path);
_Noreturn void log_leave(int code);
void log_line(const char *format, ...);
const char *log_kept(int number);
_Noreturn void log_fatal(const char *format, ...);

#endif
