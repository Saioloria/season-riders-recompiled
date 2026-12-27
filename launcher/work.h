#ifndef SR_LAUNCHER_WORK_H
#define SR_LAUNCHER_WORK_H

#include <stdbool.h>

#define DRIVES 4

typedef enum { WORK_IDLE, WORK_RUNNING, WORK_DONE, WORK_FAILED } work_state_t;
typedef enum { STEP_READ, STEP_TRANSLATE, STEP_BUILD, STEPS } work_step_t;

typedef struct {
    work_state_t state;
    work_step_t step;
    float part;
    int game;
    bool playable, again;
    char error[16], detail[160];
} work_t;

typedef struct {
    char path[8], label[64];
} drive_t;

extern work_t work;
extern char work_program[1024];

bool work_start(const char *source, int game);
bool work_again(int game);
void work_update(void);
void work_stop(void);
void work_forget(void);
float work_progress(void);
int work_drives(drive_t *drives);

#endif
