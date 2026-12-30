#ifndef SR_MESH_H
#define SR_MESH_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    const uint8_t *vertices;
    const uint16_t *indices;
    const float *world;
    uint32_t stride, first, count;
    int32_t base;
    bool strip;
} mesh_t;

#endif
