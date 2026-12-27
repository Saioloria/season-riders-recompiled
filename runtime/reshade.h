#ifndef SR_RESHADE_H
#define SR_RESHADE_H

#include <stdbool.h>

#define RESHADE_FOLDER "ReShade"
#if defined(_WIN64)
#define RESHADE_LIBRARY "ReShade64.dll"
#else
#define RESHADE_LIBRARY "ReShade32.dll"
#endif

bool reshade_load(void);
bool reshade_loaded(void);

#endif
