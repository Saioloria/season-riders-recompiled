#ifndef SR_RECOMP_KNOWN_H
#define SR_RECOMP_KNOWN_H

#include <stdbool.h>
#include <stddef.h>

#define KNOWN_GAMES 4

typedef struct {
    char game[16], engine[16];
    bool cd, patched, translatable;
} known_t;

typedef struct {
    char reason[16], detail[512];
} problem_t;

bool known_exe(const char *config, const char *path, char *engine, size_t size, bool *patched, problem_t *problem);
bool known_game(const char *config, const char *folder, known_t *known, problem_t *problem);
void known_stop(void);
bool known_stopped(void);
bool known_problem(problem_t *problem, const char *reason, const char *format, ...);
void known_blame_space(problem_t *problem, const char *folder);

#endif
