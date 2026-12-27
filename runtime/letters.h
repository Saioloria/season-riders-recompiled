#ifndef SR_LETTERS_H
#define SR_LETTERS_H

#include <stdbool.h>
#include <stdint.h>

#define LETTER_KEYS 40

bool letters_open(void);
bool letters_has(uint32_t object);
uint32_t letters_first(void);
void letters_start(uint32_t window, uint32_t pattern, float width);
void letters_stop(void);
int letters_keys(uint32_t *keys);
bool letters_press(uint32_t key);
void letters_erase(void);
void letters_change_case(void);
void letters_labels(uint32_t *erase, uint32_t *change_case);

#endif
