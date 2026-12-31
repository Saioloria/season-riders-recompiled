#ifndef SR_HINTS_H
#define SR_HINTS_H

#include <stdbool.h>

typedef struct {
    const char *input, *text;
} hint_part_t;

#define ALL_HINTS 0x7FFF

void hints_draw(const hint_part_t *parts, int count, float width, float height);
void hints_show(float width, float height, bool possible);

#endif
