#ifndef SR_RECOMP_CABINET_H
#define SR_RECOMP_CABINET_H

#include <stdbool.h>
#include <stdint.h>

typedef struct cabinet cabinet_t;

cabinet_t *cabinet_open(const char *folder);
void cabinet_close(cabinet_t *cabinet);
const char *cabinet_problem(const cabinet_t *cabinet);
int cabinet_count(const cabinet_t *cabinet);
const char *cabinet_name(const cabinet_t *cabinet, int file);
bool cabinet_group(const cabinet_t *cabinet, const char *name, int *first, int *last);
bool cabinet_extract(cabinet_t *cabinet, int file, const char *path);

#endif
