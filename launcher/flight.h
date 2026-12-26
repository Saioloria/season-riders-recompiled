#ifndef SR_LAUNCHER_FLIGHT_H
#define SR_LAUNCHER_FLIGHT_H

#include <SDL3/SDL.h>
#include <stdbool.h>

#define FLIGHT_END 1.77f

void flight_begin(void);
void flight_end(void);
bool flight_can_start(void);
void flight_show(float seconds);
void flight_bind(float seconds, int first_unit);
SDL_FRect flight_opening(float seconds);

#endif
