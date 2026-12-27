#include "reshade.h"

#include <SDL3/SDL.h>
#include <windows.h>

#include "controls.h"
#include "log.h"
#include "options.h"
#include "settings.h"

static bool loaded;

bool reshade_load(void)
{
    char folder[1024];
    wchar_t wide[1024], path[1100];
    if (loaded || options.original || !settings.reshade || !controls_folder(folder, sizeof folder))
        return loaded;
    SDL_strlcat(folder, "\\" RESHADE_FOLDER, sizeof folder);
    if (!MultiByteToWideChar(CP_UTF8, 0, folder, -1, wide, (int)SDL_arraysize(wide)))
        return false;
    SDL_swprintf(path, SDL_arraysize(path), L"%ls\\" L"" RESHADE_LIBRARY, wide);
    SetEnvironmentVariableW(L"RESHADE_BASE_PATH_OVERRIDE", wide);
    loaded = LoadLibraryExW(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH) != NULL;
    log_line("ReShade: %s", loaded ? "loaded" : "not there");
    return loaded;
}

bool reshade_loaded(void)
{
    return loaded;
}
