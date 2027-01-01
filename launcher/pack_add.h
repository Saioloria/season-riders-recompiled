#ifndef SR_LAUNCHER_PACK_ADD_H
#define SR_LAUNCHER_PACK_ADD_H

#include <stdbool.h>
#include <stddef.h>

#include "packs.h"

#define ADD_FILES 32

typedef enum { ADD_NOTHING, ADD_WORKING, ADD_DONE, ADD_FOREIGN, ADD_FAILED } add_state_t;

typedef struct {
    int taken, unknown, files, looks, game;
    char name[PACK_NAME];
} add_report_t;

bool pack_add_start(const char *const *sources, int count, int game);
bool pack_add_note(const char *pack, char *note, size_t size);
add_state_t pack_add_state(add_report_t *report);
void pack_add_stop(void);

#endif
