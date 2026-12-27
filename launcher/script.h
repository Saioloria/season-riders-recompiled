#ifndef SR_LAUNCHER_SCRIPT_H
#define SR_LAUNCHER_SCRIPT_H

#include <SDL3/SDL.h>
#include <stdbool.h>

bool script_read(const char *path);
void script_update(SDL_Window *window, float seconds, SDL_FRect stage);
bool script_films(float seconds);
bool script_wants_picture(char *path, size_t size);
void script_frame(Uint64 nanoseconds);

#endif
