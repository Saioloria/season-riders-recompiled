#include <stdio.h>
#include <string.h>

#include "install.h"
#include "translate.h"

typedef struct {
    const char *name;
    const char **value;
} option_t;

static int say_usage(void)
{
    fputs("season-riders-recomp translate --exe FILE --config FILE --engine 2007-12 --form cd|patched --out FOLDER\n"
          "season-riders-recomp unpack DISC --orig FOLDER [--config FOLDER]\n"
          "season-riders-recomp compile FOLDER_WITH_SRC --host season-riders-game.exe [--compiler FOLDER] [--toolkit FOLDER] [--runtime FOLDER]\n"
          "season-riders-recomp install DISC --data FOLDER\n"
          "season-riders-recomp install --again GAME --data FOLDER\n", stderr);
    return 2;
}

static bool read_options(int argc, char **argv, const option_t *options, int count)
{
    for (int i = 0; i < argc; i += 2) {
        int found = 0;
        while (found < count && strcmp(options[found].name, argv[i]))
            found++;
        if (found == count || i + 1 == argc)
            return false;
        *options[found].value = argv[i + 1];
    }
    for (int i = 0; i < count; i++)
        if (!*options[i].value)
            return false;
    return true;
}

static void show_progress(float part, void *data)
{
    int *shown = data, percent = (int)(part * 100.0f);
    if (percent == *shown)
        return;
    *shown = percent;
    printf("%d\n", percent);
    fflush(stdout);
}

static int run_translate(int argc, char **argv)
{
    int shown = -1;
    char error[512];
    translate_t job = {.progress = show_progress, .data = &shown};
    const option_t options[] = {{"--exe", &job.exe}, {"--config", &job.config}, {"--engine", &job.engine}, {"--form", &job.form}, {"--out", &job.folder}};
    if (!read_options(argc, argv, options, sizeof options / sizeof options[0]))
        return say_usage();
    if (translate(&job, error, sizeof error))
        return 0;
    fprintf(stderr, "failed: %s\n", error);
    return 1;
}

int main(int argc, char **argv)
{
    static const struct {
        const char *name;
        int (*run)(int argc, char **argv);
    } commands[] = {{"translate", run_translate}, {"unpack", install_unpack}, {"compile", install_compile}, {"install", install_disc}};
    for (size_t i = 0; argc > 1 && i < sizeof commands / sizeof commands[0]; i++)
        if (!strcmp(commands[i].name, argv[1]))
            return commands[i].run(argc - 2, argv + 2);
    return say_usage();
}
