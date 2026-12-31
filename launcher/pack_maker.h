#ifndef SR_LAUNCHER_PACK_MAKER_H
#define SR_LAUNCHER_PACK_MAKER_H

#include <stdbool.h>

#define MAKER_MODELS 4

typedef enum { MAKER_IDLE, MAKER_LOADING, MAKER_TESTING, MAKER_READY, MAKER_WORKING, MAKER_DONE, MAKER_STOPPED, MAKER_FAILED } maker_state_t;
typedef enum { MAKER_NO_NET, MAKER_NO_CARD, MAKER_WRONG_PICTURE, MAKER_NO_SPACE, MAKER_NOT_WRITTEN, MAKER_NO_TEXTURES, MAKER_BROKE_OFF } maker_problem_t;

typedef struct {
    const char *name, *author, *licence;
    bool for_everything;
} maker_model_t;

typedef struct {
    maker_problem_t problem;
    int done, all, seconds;
} maker_report_t;

extern const maker_model_t maker_models[MAKER_MODELS];

bool maker_exists(void);
int maker_megabytes_missing(int model);
void maker_test(int model, const char *game_folder);
void maker_start(void);
void maker_stop(void);
void maker_forget(void);
maker_state_t maker_state(maker_report_t *report);
bool maker_is_busy(void);
void maker_close(void);

#endif
