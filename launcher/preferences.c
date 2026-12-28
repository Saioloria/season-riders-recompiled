#include "preferences.h"

#include <SDL3/SDL.h>
#include <string.h>

#include "games.h"
#include "log.h"
#include "phrases.h"
#include "updates.h"

preferences_t preferences;
const int window_sizes[WINDOW_SIZES][2] = {{0, 0}, {1024, 576}, {1280, 720}, {1366, 768}, {1600, 900}, {1920, 1080}, {2560, 1440}, {3200, 1800}, {3840, 2160}};

static const char *const speeches[SPEECHES] = {"de", "en"};

static const struct {
    const char *name;
    bool *flag;
    int *number, limit;
} entries[] = {
    {"original", &preferences.original, NULL, 0},
    {"plain_pictures", &preferences.plain_pictures, NULL, 0},
    {"ai_hurry", &preferences.hurry, NULL, 0},
    {"display", NULL, &preferences.display, DISPLAYS - 1},
    {"game_window", NULL, &preferences.size, WINDOW_SIZES - 1},
    {"updates", NULL, &preferences.updates, CHANNELS - 1},
    {"game", NULL, &preferences.game, GAMES - 1},
};

static SDL_Rect screen(void)
{
    SDL_Rect area = {0, 0, 1280, 720};
    SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &area);
    return area;
}

bool preferences_size_fits(int size)
{
    SDL_Rect area = screen();
    return window_sizes[size][0] <= area.w && window_sizes[size][1] <= area.h;
}

void preferences_window_size(int *width, int *height)
{
    SDL_Rect area = screen();
    int size = preferences.size;
    for (int i = 1; !preferences.size && i < WINDOW_SIZES; i++)
        if (window_sizes[i][0] * 10 <= area.w * 9 && window_sizes[i][1] * 10 <= area.h * 9)
            size = i;
    size = SDL_max(size, 1);
    *width = window_sizes[size][0];
    *height = window_sizes[size][1];
}

static void path_of(char *path, size_t size)
{
    SDL_snprintf(path, size, "%s/launcher.ini", games_settings_folder());
}

static void read_line(const char *name, const char *value)
{
    for (int i = 0; i < SPEECHES && !strcmp(name, "language"); i++)
        if (!strcmp(value, speeches[i]))
            phrases_speech = (speech_t)i;
    if (!strcmp(name, "windowed") && !strcmp(value, "on"))
        preferences.display = DISPLAY_WINDOW;
    for (size_t i = 0; i < SDL_arraysize(entries); i++) {
        if (strcmp(name, entries[i].name))
            continue;
        if (entries[i].flag)
            *entries[i].flag = !strcmp(value, "on");
        else
            *entries[i].number = SDL_clamp(SDL_atoi(value), 0, entries[i].limit);
    }
}

void preferences_load(void)
{
    char path[1024], name[32], value[32];
    phrases_guess();
    path_of(path, sizeof path);
    char *text = SDL_LoadFile(path, NULL);
    for (char *line = text; line && *line;) {
        char *next = strchr(line, '\n');
        if (SDL_sscanf(line, "%31[a-z_] = %31[a-z0-9]", name, value) == 2)
            read_line(name, value);
        line = next ? next + 1 : NULL;
    }
    SDL_free(text);
}

void preferences_save(void)
{
    char path[1024];
    path_of(path, sizeof path);
    SDL_IOStream *file = SDL_IOFromFile(path, "w");
    if (!file) {
        log_line("the launcher cannot save its settings: %s", SDL_GetError());
        return;
    }
    SDL_IOprintf(file, "language = %s\n", speeches[phrases_speech]);
    for (size_t i = 0; i < SDL_arraysize(entries); i++) {
        if (entries[i].flag)
            SDL_IOprintf(file, "%s = %s\n", entries[i].name, *entries[i].flag ? "on" : "off");
        else
            SDL_IOprintf(file, "%s = %d\n", entries[i].name, *entries[i].number);
    }
    SDL_CloseIO(file);
}
