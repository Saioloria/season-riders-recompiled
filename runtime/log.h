#ifndef SR_LOG_H
#define SR_LOG_H

#include <stdbool.h>

bool log_open(const char *path);
void log_line(const char *format, ...);
__declspec(noreturn) void log_fatal(const char *format, ...);

#endif
