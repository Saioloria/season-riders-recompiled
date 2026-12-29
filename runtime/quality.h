#ifndef SR_QUALITY_H
#define SR_QUALITY_H

#include <stdbool.h>

typedef enum { LEVEL_LOW, LEVEL_MEDIUM, LEVEL_HIGH, LEVEL_HIGHEST, QUALITIES } quality_t;

quality_t quality_level(void);
int quality_edges(int width, int height);
int quality_sharpness(void);
float quality_scale(int width, int height);
bool quality_wants_packs(void);
bool quality_wants_looks(void);
bool quality_is_plain(void);
bool quality_is_old(void);
void quality_turn_plain(void);
void quality_watch(void);
void quality_test_slow(int milliseconds);

#endif
