#include "packs.h"

#include <SDL3/SDL.h>
#include <string.h>

#include "texture_key.h"

typedef struct {
    char (*names)[PACK_NAME];
    int count;
} search_t;

static SDL_EnumerationResult SDLCALL take_folder(void *data, const char *folder, const char *name)
{
    search_t *search = data;
    char path[1200];
    SDL_PathInfo info;
    SDL_snprintf(path, sizeof path, "%s%s", folder, name);
    if (name[0] != '.' && strlen(name) < PACK_NAME && search->count < PACKS && SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_DIRECTORY)
        SDL_strlcpy(search->names[search->count++], name, PACK_NAME);
    return SDL_ENUM_CONTINUE;
}

static int SDLCALL by_name(const void *a, const void *b)
{
    return SDL_strcasecmp(a, b);
}

int packs_find(const char *game, char names[PACKS][PACK_NAME])
{
    char folder[1100];
    search_t search = {names, 0};
    SDL_snprintf(folder, sizeof folder, "%s/" TEXTURE_PACKS, game);
    SDL_EnumerateDirectory(folder, take_folder, &search);
    SDL_qsort(names, (size_t)search.count, PACK_NAME, by_name);
    return search.count;
}
