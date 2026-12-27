#ifndef SR_BARE_STDLIB_H
#define SR_BARE_STDLIB_H

#include <stddef.h>

_Noreturn void abort(void);
void free(void *memory);
void *malloc(size_t size);
int posix_memalign(void **memory, size_t alignment, size_t size);

#endif
