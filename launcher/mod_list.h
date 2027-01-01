#ifndef SR_LAUNCHER_MOD_LIST_H
#define SR_LAUNCHER_MOD_LIST_H

#include "mod_files.h"

typedef struct {
    int files, covered;
    const char *covered_by;
} mod_facts_t;

const mod_t *mod_list(const char *game, int *count);
mod_facts_t mod_list_facts(int number);
void mod_list_forget(void);
void mod_list_switch(int number);
void mod_list_move(int number, int step);
bool mod_list_delete(int number);
bool mod_list_blames(const char *game, SDL_Time since);

#endif
