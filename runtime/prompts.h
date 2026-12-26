#ifndef SR_PROMPTS_H
#define SR_PROMPTS_H

#include <d3d9.h>

void prompts_clear(void);
void prompts_add(const char *input, float x, float y, float size);
void prompts_add_faint(const char *input, float x, float y, float size);
void prompts_draw(IDirect3DDevice9 *device);

#endif
