#ifndef SR_LAUNCHER_RESHADE_SETUP_H
#define SR_LAUNCHER_RESHADE_SETUP_H

#include <stdbool.h>

#define RESHADE_MEGABYTES 5

typedef enum { RESHADE_MISSING, RESHADE_LOADING, RESHADE_THERE, RESHADE_FAILED } reshade_state_t;

reshade_state_t reshade_setup_state(void);
void reshade_setup_start(void);
void reshade_setup_close(void);

#endif
