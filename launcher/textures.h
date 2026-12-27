#ifndef SR_LAUNCHER_TEXTURES_H
#define SR_LAUNCHER_TEXTURES_H

#include <stdbool.h>

typedef void (*textures_progress_t)(int done, int whole);

bool textures_make(const char *folder, textures_progress_t progress);

#endif
