#ifndef SR_RECOMP_DIGEST_H
#define SR_RECOMP_DIGEST_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t state[8];
    uint64_t length;
    uint8_t block[64];
} digest_t;

uint32_t crc32_add(uint32_t sum, const uint8_t *data, size_t size);
void sha256_start(digest_t *digest);
void sha256_add(digest_t *digest, const void *data, size_t size);
void sha256_end(digest_t *digest, char text[65]);
void md5_start(digest_t *digest);
void md5_add(digest_t *digest, const void *data, size_t size);
void md5_end(digest_t *digest, uint8_t result[16]);

#endif
