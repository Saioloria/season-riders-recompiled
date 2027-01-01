#ifndef SR_LAUNCHER_PLATFORM_H
#define SR_LAUNCHER_PLATFORM_H

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef _WIN32
#define PROGRAM_ENDING ".exe"
#define CODE_FILE "code.dll"
#else
#define PROGRAM_ENDING ""
#define CODE_FILE "code.so"
#endif

typedef struct {
    SDL_AtomicInt stop, bytes;
} transfer_t;

#define DRIVES 4

typedef struct {
    char path[256], label[64];
} drive_t;

bool platform_data_folder(char *folder, size_t size);
bool platform_saves_folder(char *folder, size_t size);
bool platform_full_path(const char *from, char *path, size_t size);
int platform_headless(void);
bool platform_wants_calm(void);
bool platform_has_window(SDL_Process *process);
void platform_step_back(SDL_Process *process);
bool platform_is_written(const char *path);
bool platform_make_program(const char *path);
bool platform_set_time(const char *path, SDL_Time time);
bool platform_has_space(const char *folder, Uint64 bytes);
bool platform_delete_folder(const char *folder, bool for_good);
int platform_drives(drive_t *drives, int most);
int platform_old_places(char (*places)[512], int most);
bool platform_fetch(const char *url, const char *path, transfer_t *transfer);

#endif
