#ifndef SR_LAUNCHER_SHARPENING_H
#define SR_LAUNCHER_SHARPENING_H

#include <stdbool.h>

bool sharpening_done(int game);
bool sharpening_start(int game);
void sharpening_update(void);
void sharpening_stop(void);
int sharpening_game(void);
float sharpening_progress(void);

#endif
