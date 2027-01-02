#ifndef SR_OPTIONS_H
#define SR_OPTIONS_H

#include <stdbool.h>
#include "system.h"

#define OPTION_PATH 1024

typedef struct {
    char game[OPTION_PATH];
    char exe[OPTION_PATH];
    char code[OPTION_PATH];
    char user[OPTION_PATH];
    char log[OPTION_PATH];
    char shots[OPTION_PATH];
    char script[OPTION_PATH];
    char disc[OPTION_PATH];
    char sound[OPTION_PATH];
    char watch[OPTION_PATH];
    unsigned seconds;
    unsigned frame_rate;
    unsigned cold_shaders;
    int width, height, row;
    bool windowed;
    bool original;
    bool verify, speed, real_pace, trace, repeatable;
    bool display_input, simulated;
    bool load, new_game;
    bool first_start;
    bool ride;
    bool version;
    bool measure;
    float card_times, processor_times;
} options_t;

extern options_t options;

bool options_parse(int argc, char **argv);
bool options_find_executable(const char *name);
void options_usage(void);

#endif
