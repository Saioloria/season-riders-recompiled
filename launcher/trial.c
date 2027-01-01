#include "trial.h"

#include <string.h>

#include "book.h"
#include "controls.h"
#include "games.h"
#include "log.h"
#include "platform.h"

#define LONGEST 180000
#define FOLDER "%s/measure"
#define FRAME 1000.0f

trial_t trial;

static const char *const way_names[WAYS] = {"original", "nostalgia", "remastered"};
static SDL_Process *process;
static SDL_IOStream *kept;
static Uint64 began;
static play_way_t way;
static char line[1400], folder[1024];
static size_t length;

static void place(char *path, size_t size, const char *name)
{
    SDL_snprintf(path, size, FOLDER "/%s", games_settings_folder(), name);
}

static int find_way(const char *name)
{
    for (int i = 0; i < WAYS; i++)
        if (!strcmp(name, way_names[i]))
            return i;
    return -1;
}

static void in_folder(char *path, size_t size, const char *from)
{
    const char *name = from;
    for (const char *at = from; *at; at++)
        if (*at == '/' || *at == '\\')
            name = at + 1;
    SDL_snprintf(path, size, "%s/shots/%s", folder, name);
}

static bool is_step(const trial_step_t *step, const char *resolution, const char *edges)
{
    return step->way == way && !strcmp(step->resolution, resolution) && !strcmp(step->edges, edges);
}

static void take_step(const char *text, bool done)
{
    int number;
    char resolution[8], edges[8];
    float card = 0.0f, processor = 0.0f;
    if (SDL_sscanf(text, "%d %7s %7s %f %f", &number, resolution, edges, &card, &processor) < 3 || number < 1)
        return;
    if (!done) {
        trial.current = 0;
        while (trial.current < trial.step_count && !is_step(&trial.steps[trial.current], resolution, edges))
            trial.current++;
        trial.step_count = SDL_min(SDL_max(trial.step_count, trial.current + 1), TRIAL_STEPS);
    }
    if (trial.current >= trial.step_count)
        return;
    trial_step_t *step = &trial.steps[trial.current];
    step->way = way;
    step->done = done;
    SDL_strlcpy(step->resolution, resolution, sizeof step->resolution);
    SDL_strlcpy(step->edges, edges, sizeof step->edges);
    step->frames = SDL_max(card, processor) > 0.0f ? (int)(FRAME / SDL_max(card, processor)) : 0;
}

static void take_found(const char *text)
{
    char name[24];
    int step, rate, reach, enough;
    if (SDL_sscanf(text, "%23s %d %d %d %d", name, &step, &rate, &reach, &enough) != 5 || find_way(name) < 0)
        return;
    way_result_t *result = &trial.ways[find_way(name)];
    result->known = true;
    result->step = SDL_clamp(step, 0, SETTING_STEPS_OF_PICTURE);
    result->rate = rate;
    result->reach = reach;
    result->enough = enough != 0;
}

static void take_ride(way_result_t *result, const char *text)
{
    int skipped = 0;
    if (SDL_sscanf(text, "%d %d %n", &result->pictures, &result->pictures_a_second, &skipped) == 2 && skipped)
        in_folder(result->ride, sizeof result->ride, text + skipped);
}

static void understand(const char *text)
{
    char name[24];
    int skipped = 0, game;
    if (strncmp(text, "measure ", 8))
        return;
    if (kept)
        SDL_IOprintf(kept, "%s\n", text);
    text += 8;
    if (SDL_sscanf(text, "screen %d %d %23s", &trial.width, &trial.height, name) == 3) {
        game = games_by_id(name);
        trial.game = SDL_max(game, 0);
    } else if (SDL_sscanf(text, "film %d %n", &trial.film_count, &skipped) == 1 && skipped) {
        in_folder(trial.film, sizeof trial.film, text + skipped);
    } else if (SDL_sscanf(text, "look %23s", name) == 1 && find_way(name) >= 0) {
        way = (play_way_t)find_way(name);
    } else if (!strncmp(text, "try ", 4)) {
        take_step(text + 4, false);
    } else if (!strncmp(text, "step ", 5)) {
        take_step(text + 5, true);
    } else if (!strncmp(text, "found ", 6)) {
        take_found(text + 6);
    } else if (SDL_sscanf(text, "view %23s %n", name, &skipped) == 1 && skipped && find_way(name) >= 0) {
        in_folder(trial.ways[find_way(name)].view, sizeof trial.ways[0].view, text + skipped);
    } else if (!strncmp(text, "rides ", 6)) {
        trial.rides++;
    } else if (SDL_sscanf(text, "ride %23s %n", name, &skipped) == 1 && skipped && find_way(name) >= 0) {
        take_ride(&trial.ways[find_way(name)], text + skipped);
    } else if (!strncmp(text, "done", 4)) {
        trial.state = TRIAL_DONE;
    } else if (!strncmp(text, "failed", 6)) {
        trial.state = TRIAL_FAILED;
    }
}

static bool write_settings(void)
{
    char path[1100];
    SDL_snprintf(path, sizeof path, "%s/user", folder);
    if (!SDL_CreateDirectory(path))
        return false;
    SDL_strlcat(path, "/controls.ini", sizeof path);
    SDL_IOStream *file = SDL_IOFromFile(path, "w");
    if (!file)
        return false;
    const char *pack = settings.pack[0] ? settings.pack : book_first_pack(trial.game);
    SDL_IOprintf(file, "[game]\ncontrols_chosen = yes\ntexture_pack = %s\n", pack[0] ? pack : "original");
    if (settings.graphics)
        SDL_IOprintf(file, "graphics = %s\n", settings_graphics[settings.graphics]);
    return SDL_CloseIO(file);
}

static bool fail(const char *text)
{
    log_line("measuring failed: %s", text);
    trial.state = TRIAL_FAILED;
    return false;
}

bool trial_start(int number, int width, int height)
{
    const game_t *game = &games[number];
    const char *arguments[24];
    char user[1100], shots[1100], log[1100], size[32], path[1100];
    int count = 0;
    if (process)
        return false;
    trial = (trial_t){.state = TRIAL_RUNS, .game = number, .width = width, .height = height};
    length = 0;
    way = WAY_ORIGINAL;
    place(folder, sizeof folder, "new");
    platform_delete_folder(folder, true);
    if (!write_settings())
        return fail(SDL_GetError());
    SDL_snprintf(user, sizeof user, "%s/user", folder);
    SDL_snprintf(shots, sizeof shots, "%s/shots", folder);
    SDL_snprintf(log, sizeof log, FOLDER ".log", games_settings_folder());
    SDL_snprintf(size, sizeof size, "%dx%d", width, height);
    arguments[count++] = game->program;
    arguments[count++] = "--game";
    arguments[count++] = game->folder;
    if (game->code[0]) {
        arguments[count++] = "--code";
        arguments[count++] = game->code;
    }
    arguments[count++] = "--user";
    arguments[count++] = user;
    arguments[count++] = "--log";
    arguments[count++] = log;
    arguments[count++] = "--shots";
    arguments[count++] = shots;
    arguments[count++] = "--size";
    arguments[count++] = size;
    arguments[count++] = "--measure";
    arguments[count] = NULL;
    SDL_PropertiesID wanted = SDL_CreateProperties();
    SDL_SetPointerProperty(wanted, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)arguments);
    SDL_SetNumberProperty(wanted, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
    SDL_SetNumberProperty(wanted, SDL_PROP_PROCESS_CREATE_STDERR_NUMBER, SDL_PROCESS_STDIO_NULL);
    process = SDL_CreateProcessWithProperties(wanted);
    SDL_DestroyProperties(wanted);
    if (!process)
        return fail(SDL_GetError());
    SDL_snprintf(path, sizeof path, "%s/result.txt", folder);
    kept = SDL_IOFromFile(path, "w");
    SDL_snprintf(line, sizeof line, "measure screen %d %d %s", width, height, game->id);
    understand(line);
    began = SDL_GetTicks();
    log_line("measuring %s at %s", game->id, size);
    return true;
}

static void read_output(void)
{
    SDL_IOStream *output = SDL_GetProcessOutput(process);
    char part[256];
    for (size_t count; (count = SDL_ReadIO(output, part, sizeof part)) > 0;) {
        for (size_t i = 0; i < count; i++) {
            if (part[i] != '\n' && length < sizeof line - 1) {
                line[length++] = part[i];
                continue;
            }
            length -= length && line[length - 1] == '\r';
            line[length] = 0;
            understand(line);
            length = 0;
        }
    }
}

static void keep_result(void)
{
    char last[1024], path[1100];
    place(last, sizeof last, "last");
    SDL_snprintf(path, sizeof path, "%s/user", folder);
    platform_delete_folder(path, true);
    platform_delete_folder(last, true);
    if (!SDL_RenamePath(folder, last)) {
        log_line("the result stays in %s: %s", folder, SDL_GetError());
        return;
    }
    SDL_strlcpy(folder, last, sizeof folder);
    trial_t now = trial;
    in_folder(trial.film, sizeof trial.film, now.film);
    for (int i = 0; i < WAYS; i++) {
        if (now.ways[i].view[0])
            in_folder(trial.ways[i].view, sizeof trial.ways[i].view, now.ways[i].view);
        if (now.ways[i].ride[0])
            in_folder(trial.ways[i].ride, sizeof trial.ways[i].ride, now.ways[i].ride);
    }
}

static void end(void)
{
    if (kept)
        SDL_CloseIO(kept);
    kept = NULL;
    SDL_DestroyProcess(process);
    process = NULL;
    log_line("measuring took %.1f s: %s", (double)(SDL_GetTicks() - began) / 1000.0, trial.state == TRIAL_DONE ? "done" : "no result");
    if (trial.state == TRIAL_DONE)
        keep_result();
    else
        platform_delete_folder(folder, true);
}

void trial_update(void)
{
    int code;
    if (!process)
        return;
    read_output();
    if (SDL_WaitProcess(process, false, &code)) {
        read_output();
        if (trial.state != TRIAL_DONE || !trial.ways[WAY_NOSTALGIA].known) {
            log_line("the measuring game ended with %d", code);
            trial.state = TRIAL_FAILED;
        }
        end();
    } else if (SDL_GetTicks() - began > LONGEST) {
        log_line("measuring takes too long");
        trial_stop();
        trial.state = TRIAL_FAILED;
    }
}

void trial_stop(void)
{
    if (!process)
        return;
    SDL_KillProcess(process, true);
    SDL_WaitProcess(process, true, NULL);
    trial.state = TRIAL_NOTHING;
    end();
}

bool trial_is_kept(void)
{
    char path[1100];
    place(path, sizeof path, "last/result.txt");
    return SDL_GetPathInfo(path, NULL);
}

bool trial_load(void)
{
    char path[1100];
    if (process)
        return false;
    place(folder, sizeof folder, "last");
    SDL_snprintf(path, sizeof path, "%s/result.txt", folder);
    char *text = SDL_LoadFile(path, NULL), *rest = NULL;
    trial = (trial_t){0};
    way = WAY_ORIGINAL;
    for (char *part = text ? SDL_strtok_r(text, "\r\n", &rest) : NULL; part; part = SDL_strtok_r(NULL, "\r\n", &rest))
        understand(part);
    SDL_free(text);
    if (trial.state == TRIAL_DONE && trial.ways[WAY_NOSTALGIA].known)
        return true;
    trial = (trial_t){0};
    return false;
}

play_way_t trial_recommended(void)
{
    if (trial.ways[WAY_REMASTERED].known && trial.ways[WAY_REMASTERED].enough)
        return WAY_REMASTERED;
    return WAY_NOSTALGIA;
}

void trial_use(play_way_t chosen)
{
    const way_result_t *result = &trial.ways[chosen == WAY_REMASTERED && trial.ways[WAY_REMASTERED].known ? WAY_REMASTERED : WAY_NOSTALGIA];
    settings_use_way(chosen, book_first_pack(trial.game));
    settings.controls_chosen = true;
    if (result->known) {
        settings.measured = result->step;
        settings.measured_rows = trial.height;
        settings.measured_rate = result->rate;
        settings.lowered = 0;
    }
    controls_save();
    log_line("way to play: %s, step %d of %d at %d rows, %d FPS", way_names[chosen], settings.measured, SETTING_STEPS_OF_PICTURE, settings.measured_rows, settings.measured_rate);
}
