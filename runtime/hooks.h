#ifndef SR_HOOKS_H
#define SR_HOOKS_H

#include "recomp_types.h"

extern const recomp_func_t lifted_animate;

void hook_animate(void);
void hooks_report(void);

#endif
