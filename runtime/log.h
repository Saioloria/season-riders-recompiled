#ifndef SR_LOG_H
#define SR_LOG_H

#include <stdbool.h>

#define LOG_KEPT 80

bool log_open(const char *path);
void log_line(const char *format, ...);
const char *log_kept(int number);
__declspec(noreturn) void log_fatal(const char *format, ...);

#endif
