#ifndef SR_PROMPTS_H
#define SR_PROMPTS_H

#include <SDL3/SDL.h>
#include <d3d9.h>

void prompts_clear(void);
void prompts_add(const char *input, float x, float y, float size);
void prompts_add_picture(const char *name, float x, float y, float size, float strength);
void prompts_add_caption(const char *text, float x, float y, float width, float height, bool plate);
void prompts_add_lines(const char *text, float left, float top, float line);
void prompts_add_faint(const char *input, float x, float y, float size);
SDL_Surface *prompts_picture(const char *name);
void prompts_forget(void);
void prompts_draw(IDirect3DDevice9 *device);
void prompts_report(void);

#endif
