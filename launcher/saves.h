#ifndef SR_LAUNCHER_SAVES_H
#define SR_LAUNCHER_SAVES_H

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stddef.h>

typedef struct {
    int taken, known, foreign, failed;
    int game, missing_game;
    char name[64];
} import_t;

int saves_game_of(const void *bytes, size_t size);
import_t saves_import(const char *const *files, int count);
int saves_export(char *path, size_t size);
void saves_file_name(char *name, size_t size);

#endif
