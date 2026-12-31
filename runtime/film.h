#ifndef SR_FILM_H
#define SR_FILM_H

#include <stdbool.h>
#include <stdint.h>

void film_start(float seconds);
bool film_runs(void);
const char *film_picture(void);
int film_number(void);
void film_next(void);
uint32_t film_ticks(void);
uint64_t film_nanoseconds(void);
void film_count_from_here(void);
void film_skip_gap(void);
bool film_counts(void);
void film_wait(uint64_t until);
void film_wait_pictures(int count);

#endif
