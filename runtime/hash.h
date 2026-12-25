#ifndef SR_HASH_H
#define SR_HASH_H

#include <stdbool.h>
#include <stdint.h>

bool hash_file(const char *path, uint8_t digest[32]);

#endif
