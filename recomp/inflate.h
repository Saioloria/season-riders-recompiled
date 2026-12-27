#ifndef SR_RECOMP_INFLATE_H
#define SR_RECOMP_INFLATE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    size_t (*read)(void *data, uint8_t *bytes, size_t size);
    bool (*write)(void *data, const uint8_t *bytes, size_t size);
    void *data;
} flow_t;

bool inflate_stream(const flow_t *flow);
bool inflate_block(const uint8_t *packed, size_t packed_size, uint8_t *output, size_t room, size_t *size);

#endif
