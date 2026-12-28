#ifndef SR_FILM_H
#define SR_FILM_H

#include <stdbool.h>
#include <stdint.h>

void film_start(float seconds);
bool film_runs(void);
const char *film_picture(void);
void film_next(void);
uint32_t film_ticks(void);
uint64_t film_nanoseconds(void);

#endif
