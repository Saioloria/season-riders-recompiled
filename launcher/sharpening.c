#include "sharpening.h"

#include <SDL3/SDL.h>

#include "games.h"
#include "log.h"
#include "texture_key.h"

#define NONE (-1)
#define LINE 64
#define PROGRAM "season-riders-launcher.exe"

static SDL_Process *process;
static int working = NONE;
static float progress;

static void path_of(int game, char *path, size_t size)
{
    SDL_snprintf(path, size, "%s\\" SHARP_FILE, games[game].folder);
}

bool sharpening_done(int game)
{
    char path[600];
    path_of(game, path, sizeof path);
    return games[game].state != GAME_MISSING && SDL_GetPathInfo(path, NULL);
}

bool sharpening_start(int game)
{
    char program[1024];
    if (process || games[game].state == GAME_MISSING)
        return false;
    SDL_snprintf(program, sizeof program, "%s" PROGRAM, SDL_GetBasePath());
    const char *arguments[] = {program, "--root", games_root(), "--user", games_settings_folder(), "--log", "textures.log", "--textures", games[game].id, NULL};
    char log[1024];
    SDL_snprintf(log, sizeof log, "%s\\textures.log", games_settings_folder());
    arguments[6] = log;
    process = SDL_CreateProcess(arguments, true);
    working = process ? game : NONE;
    progress = 0.0f;
    log_line("textures of %s: %s", games[game].id, process ? "started" : SDL_GetError());
    return process != NULL;
}

static void understand(const char *line)
{
    float part;
    if (SDL_sscanf(line, "part %f", &part) == 1)
        progress = SDL_clamp(part, 0.0f, 1.0f);
}

void sharpening_update(void)
{
    static char line[LINE];
    static size_t length;
    char part[256];
    int code;
    if (!process)
        return;
    SDL_IOStream *output = SDL_GetProcessOutput(process);
    for (size_t count; output && (count = SDL_ReadIO(output, part, sizeof part)) > 0;)
        for (size_t i = 0; i < count; i++) {
            if (part[i] != '\n' && length + 1 < sizeof line) {
                line[length++] = part[i];
                continue;
            }
            line[length] = 0;
            understand(line);
            length = 0;
        }
    if (!SDL_WaitProcess(process, false, &code))
        return;
    log_line("textures of %s: ended with %d", games[working].id, code);
    SDL_DestroyProcess(process);
    process = NULL;
    working = NONE;
}

void sharpening_stop(void)
{
    if (!process)
        return;
    SDL_KillProcess(process, true);
    SDL_DestroyProcess(process);
    process = NULL;
    working = NONE;
}

int sharpening_game(void)
{
    return working;
}

float sharpening_progress(void)
{
    return progress;
}
