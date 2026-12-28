#ifndef SR_LAUNCHER_TEXTURES_H
#define SR_LAUNCHER_TEXTURES_H

#include <SDL3/SDL.h>
#include <stdbool.h>

#define TEXTURES_FOLDER "Textures of the game"

typedef struct {
    char name[96];
    Uint64 key;
    Uint32 width, height;
    bool see_through;
    const Uint8 *pixels;
} game_texture_t;

typedef bool (*textures_each_t)(void *data, const game_texture_t *texture);

int textures_each(const char *folder, bool only_scenery, textures_each_t each, void *data);
typedef void (*textures_sum_t)(void *data, const char *name, Uint32 sum);

bool textures_sums(const char *folder, textures_sum_t each, void *data);
bool textures_write_names(const char *folder);
bool textures_have_names(const char *folder);
bool textures_save_all(const char *folder);
void textures_stop_saving(void);
int textures_saved(int *whole);

#endif
