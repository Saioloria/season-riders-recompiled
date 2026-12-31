#ifndef SR_CAPTION_H
#define SR_CAPTION_H

#include <SDL3/SDL.h>

float caption_width(const char *text, float height);
SDL_Surface *caption_draw(const char *text, int width, int height, bool plate);
SDL_Surface *caption_draw_lines(const char *text, int line);

#endif
