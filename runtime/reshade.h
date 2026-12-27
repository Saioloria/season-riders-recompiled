#ifndef SR_RESHADE_H
#define SR_RESHADE_H

#include <stdbool.h>

#define RESHADE_FOLDER "ReShade"
#define RESHADE_LIBRARY "ReShade32.dll"

bool reshade_load(void);
bool reshade_loaded(void);

#endif
