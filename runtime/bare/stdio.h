#ifndef SR_BARE_STDIO_H
#define SR_BARE_STDIO_H

#include <stddef.h>

typedef struct bare_file FILE;

#ifdef __APPLE__
extern FILE *__stderrp;
#define stderr __stderrp
#else
extern FILE *stderr;
#endif

int fprintf(FILE *file, const char *format, ...) __attribute__((format(printf, 2, 3)));

#endif
