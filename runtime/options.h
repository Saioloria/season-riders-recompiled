#ifndef SR_OPTIONS_H
#define SR_OPTIONS_H

#include <stdbool.h>
#include "system.h"

typedef struct {
    char game[MAX_PATH];
    char exe[MAX_PATH];
    char code[MAX_PATH];
    char user[MAX_PATH];
    char log[MAX_PATH];
    char shots[MAX_PATH];
    char script[MAX_PATH];
    char disc[MAX_PATH];
    char sound[MAX_PATH];
    unsigned seconds;
    unsigned frame_rate;
    int width, height, row;
    bool windowed;
    bool original;
    bool verify, speed, trace;
    bool display_input, simulated;
    bool load, new_game;
    bool first_start;
    bool ride;
    bool version;
} options_t;

extern options_t options;

bool options_parse(int argc, char **argv);
bool options_find_executable(const char *name);
void options_usage(void);

#endif
