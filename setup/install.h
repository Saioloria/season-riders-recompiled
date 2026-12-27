#ifndef SR_SETUP_INSTALL_H
#define SR_SETUP_INSTALL_H

#include <stdbool.h>

#include "words.h"

typedef enum { INSTALL_IDLE, INSTALL_RUNNING, INSTALL_DONE, INSTALL_FAILED } install_state_t;

typedef struct {
    char folder[1024];
    bool desktop, menu, waits;
} plan_t;

bool install_start(const plan_t *plan);
bool install_remove(const char *folder);
void install_stop(void);
install_state_t install_state(void);
float install_part(void);
word_t install_error(void);
void install_forget(void);
bool install_is_here(const char *folder);

#endif
