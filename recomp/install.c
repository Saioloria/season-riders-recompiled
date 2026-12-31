#include "install.h"

#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#define read _read
#else
#include <unistd.h>
#endif

#include "compile.h"
#include "files.h"
#include "source.h"
#include "translate.h"

#ifdef _WIN32
#define HOST "season-riders-game.exe"
#else
#define HOST "season-riders-game"
#endif
#define TEMPORARY ".unpack-*"
#define STEP 0.004f

typedef struct {
    const char *source, *again, *data, *orig, *gen, *host, *config, *compiler, *toolkit, *runtime, *engine, *form, *jobs;
} choices_t;

typedef struct {
    const char *name;
    float last;
} report_t;

static bool take(int argc, char **argv, choices_t *choices)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    const struct {
        const char *name;
        const char **value;
    } options[] = {{"--again", &choices->again}, {"--data", &choices->data}, {"--orig", &choices->orig}, {"--gen", &choices->gen}, {"--host", &choices->host}, {"--config", &choices->config},
                   {"--compiler", &choices->compiler}, {"--toolkit", &choices->toolkit}, {"--runtime", &choices->runtime}, {"--engine", &choices->engine}, {"--form", &choices->form}, {"--jobs", &choices->jobs}};
    for (int i = 0; i < argc; i++) {
        bool known = false;
        for (size_t k = 0; k < SDL_arraysize(options) && i + 1 < argc && !known; k++) {
            known = !strcmp(argv[i], options[k].name);
            if (known)
                *options[k].value = argv[++i];
        }
        if (!known && argv[i][0] != '-' && !choices->source) {
            choices->source = argv[i];
        } else if (!known) {
            fprintf(stderr, "unknown option or missing value: %s\n", argv[i]);
            return false;
        }
    }
    const char *base = SDL_GetBasePath(), *data = choices->data ? choices->data : ".";
    const struct {
        const char **value, *folder, *name;
    } usual[] = {{&choices->orig, data, "/orig"}, {&choices->gen, data, "/gen"}, {&choices->host, base, HOST}, {&choices->config, base, "config"},
                 {&choices->compiler, base, "clang"}, {&choices->toolkit, base, "pcrecomp"}, {&choices->runtime, base, "runtime"}};
    for (size_t i = 0; i < SDL_arraysize(usual); i++)
        if (!*usual[i].value)
            *usual[i].value = files_path("%s%s", usual[i].folder, usual[i].name);
    return true;
}

static void show(float part, void *data)
{
    report_t *report = data;
    if (part < report->last + STEP && part < 1.0f)
        return;
    report->last = part;
    printf("step %s %.3f\n", report->name, (double)SDL_clamp(part, 0.0f, 1.0f));
}

static int fail(const problem_t *problem)
{
    if (known_stopped())
        printf("error stopped\n");
    else
        printf("error %s %s\n", problem->reason, problem->detail);
    return 1;
}

static int SDLCALL wait_for_stop(void *unused)
{
    char letter;
    (void)unused;
    (void)!read(0, &letter, 1);
    known_stop();
    return 0;
}

static void remove_leftovers(const char *orig)
{
    int count = 0;
    char **names = SDL_GlobDirectory(orig, TEMPORARY, 0, &count);
    for (int i = 0; names && i < count; i++) {
        char *path = files_path("%s/%s", orig, names[i]);
        if (!strpbrk(names[i], "/\\"))
            files_remove_tree(path);
        SDL_free(path);
    }
    SDL_free(names);
}

static bool translate_engine(const choices_t *choices, const known_t *known, const char *form, const char *folder, problem_t *problem)
{
    char error[400] = "";
    report_t report = {"translate", -1.0f};
    char *exe = files_path("%s/%s/%s", choices->orig, known->game, known->patched ? SOURCE_PATCHED_EXE : SOURCE_EXE), *config = files_path("%s/engine-%s.json", choices->config, known->engine);
    translate_t job = {.exe = exe, .config = config, .engine = known->engine, .form = form, .folder = folder, .progress = show, .data = &report};
    bool ok = SDL_CreateDirectory(folder) && translate(&job, error, sizeof error);
    SDL_free(exe);
    SDL_free(config);
    if (ok)
        show(1.0f, &report);
    return ok || known_problem(problem, "translate", "%s", error);
}

static bool compile_engine(const choices_t *choices, const char *folder, problem_t *problem)
{
    report_t report = {"build", -1.0f};
    compile_t job = {.folder = folder, .compiler = choices->compiler, .host = choices->host, .toolkit = choices->toolkit, .runtime = choices->runtime,
                     .jobs = choices->jobs ? SDL_atoi(choices->jobs) : SDL_max(SDL_GetNumLogicalCPUCores() - 1, 1), .progress = show, .data = &report};
    return compile_library(&job, problem);
}

static bool can_play(const choices_t *choices)
{
#ifdef _WIN32
    (void)choices;
    return true;
#else
    return files_exist(choices->host);
#endif
}

static bool build_code(const choices_t *choices, const known_t *known, problem_t *problem)
{
    const char *form = known->patched ? "patched" : "cd";
    char *folder = files_path("%s/%s%s", choices->gen, known->engine, known->patched ? "-patched" : ""), *source = files_path("%s/src", folder);
    bool ok = compile_is_current(folder, choices->host) || (translate_engine(choices, known, form, folder, problem) && !known_stopped() && (!can_play(choices) || compile_engine(choices, folder, problem)));
    if (ok)
        files_remove_tree(source);
    else
        known_blame_space(problem, choices->orig);
    SDL_free(folder);
    SDL_free(source);
    return ok;
}

int install_unpack(int argc, char **argv)
{
    choices_t choices = {0};
    known_t known;
    problem_t problem = {0};
    report_t report = {"read", -1.0f};
    if (!take(argc, argv, &choices) || !choices.source)
        return 2;
    source_t job = {choices.source, choices.orig, choices.config, show, &report};
    if (!source_unpack(&job, &known, &problem))
        return fail(&problem);
    printf("game %s\n", known.game);
    return 0;
}

int install_compile(int argc, char **argv)
{
    choices_t choices = {0};
    problem_t problem = {0};
    if (!take(argc, argv, &choices) || !choices.source)
        return 2;
    return compile_engine(&choices, choices.source, &problem) ? 0 : fail(&problem);
}

int install_disc(int argc, char **argv)
{
    choices_t choices = {0};
    known_t known;
    problem_t problem = {0};
    report_t report = {"read", -1.0f};
    bool ok;
    if (!take(argc, argv, &choices) || !choices.source == !choices.again)
        return 2;
    SDL_DetachThread(SDL_CreateThread(wait_for_stop, "stop", NULL));
    if (choices.again) {
        char *folder = files_path("%s/%s", choices.orig, choices.again);
        ok = known_game(choices.config, folder, &known, &problem);
        SDL_free(folder);
        show(1.0f, &report);
    } else {
        source_t job = {choices.source, choices.orig, choices.config, show, &report};
        remove_leftovers(choices.orig);
        ok = source_unpack(&job, &known, &problem);
    }
    if (!ok)
        return fail(&problem);
    printf("game %s\n", known.game);
    if (known.translatable && !build_code(&choices, &known, &problem))
        return fail(&problem);
    printf("done %s\n", known.translatable && can_play(&choices) ? "playable" : "read");
    return 0;
}
