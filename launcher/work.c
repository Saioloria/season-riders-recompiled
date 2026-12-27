#include "work.h"

#include <SDL3/SDL.h>
#include <string.h>
#include <windows.h>

#include "games.h"
#include "log.h"

work_t work;
char work_program[1024];

#define PROGRAM "season-riders-recomp.exe"

static SDL_Process *process;
static char line[512], source[1024];
static size_t length;
static bool stopping;

static const char *const step_names[STEPS] = {"read", "translate", "build"};
static const float step_starts[STEPS + 1] = {0.0f, 0.45f, 0.65f, 1.0f};

static void fail(const char *error, const char *detail)
{
    work.state = WORK_FAILED;
    SDL_strlcpy(work.error, error, sizeof work.error);
    SDL_strlcpy(work.detail, detail, sizeof work.detail);
    log_line("reading a disc failed: %s %s", error, detail);
}

static bool run_tool(const char *option, const char *from, int game)
{
    static char places[4][640];
    const char *arguments[20];
    int count = 0;
    if (work.state == WORK_RUNNING)
        return false;
    work = (work_t){.state = WORK_RUNNING, .game = game, .again = option != NULL};
    stopping = false;
    length = 0;
    SDL_strlcpy(source, from, sizeof source);
    if (!work_program[0])
        SDL_snprintf(work_program, sizeof work_program, "%s" PROGRAM, SDL_GetBasePath());
    if (!games_root()[0] || !SDL_GetPathInfo(work_program, NULL)) {
        fail("tools", work_program);
        return false;
    }
    arguments[count++] = work_program;
    arguments[count++] = "install";
    if (option)
        arguments[count++] = option;
    arguments[count++] = source;
    arguments[count++] = "--orig";
    arguments[count++] = games_orig();
    arguments[count++] = "--gen";
    arguments[count++] = games_code();
    if (!games_is_packed()) {
        static const char *const folders[][2] = {{"--config", "config"}, {"--runtime", "runtime"}, {"--toolkit", "build\\pcrecomp"}, {"--compiler", "build\\player\\clang"}};
        for (size_t i = 0; i < SDL_arraysize(folders); i++) {
            SDL_snprintf(places[i], sizeof places[i], "%s\\%s", games_root(), folders[i][1]);
            arguments[count++] = folders[i][0];
            arguments[count++] = places[i];
        }
    }
    arguments[count] = NULL;
    SDL_PropertiesID wanted = SDL_CreateProperties();
    SDL_SetPointerProperty(wanted, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)arguments);
    SDL_SetNumberProperty(wanted, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_APP);
    SDL_SetNumberProperty(wanted, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
    SDL_SetBooleanProperty(wanted, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
    SDL_SetBooleanProperty(wanted, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, true);
    process = SDL_CreateProcessWithProperties(wanted);
    SDL_DestroyProperties(wanted);
    if (!process) {
        fail("tools", SDL_GetError());
        return false;
    }
    log_line("reading %s", source);
    return true;
}

bool work_start(const char *from, int game)
{
    return run_tool(NULL, from, game);
}

bool work_again(int game)
{
    return run_tool("--again", games[game].id, game);
}

static void understand(char *text)
{
    char word[24] = "";
    float part = 0.0f;
    if (SDL_sscanf(text, "step %23s %f", word, &part) == 2) {
        for (int i = 0; i < STEPS; i++)
            if (!strcmp(word, step_names[i]))
                work.step = (work_step_t)i;
        work.part = SDL_clamp(part, 0.0f, 1.0f);
    } else if (SDL_sscanf(text, "game %23s", word) == 1) {
        int number = games_by_id(word);
        work.game = number >= 0 ? number : work.game;
        log_line("%s", text);
    } else if (SDL_sscanf(text, "done %23s", word) == 1) {
        work.playable = !strcmp(word, "playable");
        work.state = WORK_DONE;
        log_line("%s", text);
    } else if (SDL_sscanf(text, "error %23s", word) == 1) {
        const char *detail = strchr(text + 6, ' ');
        fail(word, detail ? detail + 1 : "");
    } else if (*text) {
        log_line("install: %s", text);
    }
}

static void read_output(void)
{
    SDL_IOStream *output = SDL_GetProcessOutput(process);
    char part[256];
    for (size_t count; (count = SDL_ReadIO(output, part, sizeof part)) > 0;) {
        for (size_t i = 0; i < count; i++) {
            if (part[i] == '\n' || length == sizeof line - 1) {
                line[length] = 0;
                if (length && line[length - 1] == '\r')
                    line[length - 1] = 0;
                understand(line);
                length = 0;
            } else {
                line[length++] = part[i];
            }
        }
    }
}

void work_update(void)
{
    int code;
    if (!process)
        return;
    read_output();
    if (!SDL_WaitProcess(process, false, &code))
        return;
    read_output();
    SDL_DestroyProcess(process);
    process = NULL;
    if (stopping)
        fail("stopped", "");
    else if (work.state == WORK_RUNNING)
        fail("other", line);
}

void work_stop(void)
{
    if (!process || stopping)
        return;
    stopping = true;
    SDL_WriteIO(SDL_GetProcessInput(process), "stop\n", 5);
    SDL_FlushIO(SDL_GetProcessInput(process));
}

void work_forget(void)
{
    if (work.state != WORK_RUNNING)
        work.state = WORK_IDLE;
}

float work_progress(void)
{
    return step_starts[work.step] + (step_starts[work.step + 1] - step_starts[work.step]) * work.part;
}

int work_drives(drive_t *drives)
{
    int count = 0;
    DWORD letters = GetLogicalDrives();
    UINT mode = SetErrorMode(SEM_FAILCRITICALERRORS);
    for (int i = 0; i < 26 && count < DRIVES; i++) {
        char path[] = {(char)('A' + i), ':', '\\', 0};
        if (!(letters & 1u << i) || GetDriveTypeA(path) != DRIVE_CDROM)
            continue;
        drive_t *drive = &drives[count++];
        SDL_strlcpy(drive->path, path, sizeof drive->path);
        if (!GetVolumeInformationA(path, drive->label, sizeof drive->label, NULL, NULL, NULL, NULL, 0))
            drive->label[0] = 0;
    }
    SetErrorMode(mode);
    return count;
}
