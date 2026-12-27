#ifndef SR_RECOMP_CATALOG_H
#define SR_RECOMP_CATALOG_H

#include "decode.h"

typedef struct {
    uint32_t address, size;
    bool alias;
} entry_t;

typedef struct {
    entry_t *entries;
    size_t count;
} catalog_t;

void catalog_find(catalog_t *catalog, const program_t *program, const addresses_t *entries);

#endif
