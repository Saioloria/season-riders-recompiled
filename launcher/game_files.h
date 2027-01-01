#ifndef SR_LAUNCHER_GAME_FILES_H
#define SR_LAUNCHER_GAME_FILES_H

#include <stdbool.h>

#define GAME_FILES_FOLDER "Sounds and texts of the game"

bool game_files_save(const char *game);
int game_files_saved(int *whole);
void game_files_stop(void);

#endif
