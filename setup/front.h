#ifndef SR_SETUP_FRONT_H
#define SR_SETUP_FRONT_H

#include <stdbool.h>

#include "install.h"

typedef enum { LOOK_WINDOWS, LOOK_MACOS, LOOKS } look_t;

typedef struct {
    look_t look;
    plan_t plan;
    bool removes, removes_now, updates, updates_now, quits, wants_smaller;
} setup_t;

bool front_start(void);
void front_update(setup_t *setup, float seconds, bool calm);
void front_draw(setup_t *setup);
void front_ask_to_quit(setup_t *setup);
bool front_over_buttons(look_t look, float x);

#endif
