#ifndef SR_LAUNCHER_GRID_H
#define SR_LAUNCHER_GRID_H

#include <SDL3/SDL.h>
#include <stdbool.h>

void grid_blur(float *values, int width, int height, float sigma);
void grid_drop_small(bool *cells, int width, int height, int least);
float grid_step(float value, float middle, float steepness);
Uint8 *grid_pixel(const SDL_Surface *surface, int x, int y);

#endif
