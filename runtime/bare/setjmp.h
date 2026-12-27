#ifndef SR_BARE_SETJMP_H
#define SR_BARE_SETJMP_H

#include "jump_size.h"

typedef bare_jump_t jmp_buf;

#ifdef __APPLE__
int setjmp(jmp_buf place) __attribute__((returns_twice));
#else
int _setjmp(jmp_buf place) __attribute__((returns_twice));
#define setjmp(place) _setjmp(place)
#endif

#endif
