#ifndef SR_LAUNCHER_OLD_SAVES_H
#define SR_LAUNCHER_OLD_SAVES_H

#include <stdbool.h>

#define OLD_SAVES 32

void old_saves_look(void);
void old_saves_finish(void);
int old_saves_found(int game);
int old_saves_files(int game, const char *files[OLD_SAVES]);

#endif
