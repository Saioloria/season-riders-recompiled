#ifndef SR_LAUNCHER_RESHADE_SETUP_H
#define SR_LAUNCHER_RESHADE_SETUP_H

#include <stdbool.h>
#include <stddef.h>

#define RESHADE_MEGABYTES 5
#define RESHADE_LOOKS 48
#define RESHADE_LOOK 64
#ifdef _WIN32
#define HAS_RESHADE true
#else
#define HAS_RESHADE false
#endif

typedef enum { RESHADE_MISSING, RESHADE_LOADING, RESHADE_THERE, RESHADE_FAILED } reshade_state_t;

reshade_state_t reshade_setup_state(void);
void reshade_setup_start(void);
void reshade_setup_close(void);
bool reshade_setup_knows(const char *file, const void *bytes, size_t size);
bool reshade_setup_add(const char *file, const void *bytes, size_t size);
int reshade_setup_looks(char names[RESHADE_LOOKS][RESHADE_LOOK], int *chosen);
bool reshade_setup_choose(const char *look);

#endif
