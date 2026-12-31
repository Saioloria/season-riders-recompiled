#ifndef SR_MODS_H
#define SR_MODS_H

#include <SDL3/SDL.h>
#include <stdbool.h>

#define MOD_TEXTS "texts.txt"

bool mods_load(const char *game);
void mods_open(Uint32 handle, const char *path);
bool mods_have(Uint32 handle);
Uint32 mods_read(Uint32 handle, void *to, Uint32 size);
Sint64 mods_seek(Uint32 handle, Sint64 distance, SDL_IOWhence from);
void mods_close(Uint32 handle);
Uint8 *mods_change_texts(Uint8 *data, size_t *size, const char *language);
void mods_blame(void);

#endif
