#ifndef SR_TEXTS_H
#define SR_TEXTS_H

#include <stdbool.h>
#include <stddef.h>

bool texts_replace(int language, const char *key, const char *text, char *result, size_t size);
bool texts_make(const char *name, const char *path);

#endif
