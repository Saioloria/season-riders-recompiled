#ifndef SR_PROMPT_FILES_H
#define SR_PROMPT_FILES_H

#include <stddef.h>

typedef struct {
    const char *name;
    const unsigned char *data;
    size_t size;
} prompt_file_t;

extern const prompt_file_t prompt_files[];

#endif
