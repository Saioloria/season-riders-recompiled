#ifndef SR_TEXTS_H
#define SR_TEXTS_H

#include <stdbool.h>
#include <stddef.h>
#include <windows.h>

bool texts_replace(int language, const char *key, const char *text, char *result, size_t size);
HANDLE texts_open(const char *name);

#endif
