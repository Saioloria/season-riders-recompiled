#ifndef SR_RECOMP_FRAMES_H
#define SR_RECOMP_FRAMES_H

#include "tracer.h"

bool find_frame(tracer_t *tracer, uint32_t address, addresses_t *resumes, int *offset);

#endif
