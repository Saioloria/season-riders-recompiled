#ifndef SR_MOD_FILES_H
#define SR_MOD_FILES_H

#include <SDL3/SDL.h>
#include <stdbool.h>

#define MODS_FOLDER "mods"
#define MODS_ORDER "order.txt"
#define MODS 32
#define MOD_NAME 80
#define MOD_PATH 1200

typedef enum { MOD_OFF, MOD_ON, MOD_BROKEN } mod_state_t;

typedef struct {
    char name[MOD_NAME];
    mod_state_t state;
} mod_t;

typedef void (*mod_file_t)(void *data, const char *name, const char *path, Sint64 size);

int mods_find(const char *folder, mod_t mods[MODS]);
bool mods_keep(const char *folder, const mod_t *mods, int count);
void mods_each_file(const char *folder, const char *mod, mod_file_t take, void *data);
bool mods_knows_kind(const char *name);

#endif
