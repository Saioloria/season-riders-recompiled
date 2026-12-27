#ifndef SR_RECOMP_TRANSLATE_H
#define SR_RECOMP_TRANSLATE_H

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    const char *exe, *config, *engine, *form, *folder;
    void (*progress)(float part, void *data);
    void *data;
} translate_t;

bool translate(const translate_t *job, char *error, size_t error_size);

#endif
