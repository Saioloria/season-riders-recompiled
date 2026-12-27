#include "pack_files.h"

#include <SDL3/SDL.h>

#include "log.h"
#include "platform.h"

#define PATH 700

typedef struct {
    int count;
    double bytes;
} sum_t;

static SDL_EnumerationResult SDLCALL add(void *user, const char *folder, const char *name)
{
    sum_t *sum = user;
    SDL_PathInfo info;
    char path[PATH];
    SDL_snprintf(path, sizeof path, "%s%s", folder, name);
    if (!SDL_GetPathInfo(path, &info))
        return SDL_ENUM_CONTINUE;
    if (info.type == SDL_PATHTYPE_DIRECTORY) {
        SDL_EnumerateDirectory(path, add, sum);
    } else if (info.type == SDL_PATHTYPE_FILE) {
        sum->count++;
        sum->bytes += (double)info.size;
    }
    return SDL_ENUM_CONTINUE;
}

int pack_files_count(const char *folder, double *megabytes)
{
    sum_t sum = {0};
    SDL_EnumerateDirectory(folder, add, &sum);
    *megabytes = sum.bytes / 1048576.0;
    return sum.count;
}

bool pack_files_delete(const char *folder, bool for_good)
{
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(folder, &info) || info.type != SDL_PATHTYPE_DIRECTORY)
        return false;
    bool ok = platform_delete_folder(folder, for_good);
    log_line("texture pack %s: %s", folder, !ok ? "not deleted" : for_good ? "deleted" : "in the recycle bin");
    return ok;
}
