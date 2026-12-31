#ifndef SR_PROMPTS_H
#define SR_PROMPTS_H

#include <SDL3/SDL.h>

typedef struct {
    float left, right, top, bottom, tall;
} prompt_edges_t;

prompt_edges_t prompts_edges(const char *input, float size);
void prompts_add_from(const char *input, float left, float y, float size);
void prompts_add_up_to(const char *input, float right, float y, float size);
void prompts_add_behind(const char *input, float edge, float y, float size);
void prompts_add_above(const char *input, float x, float edge, float size);
void prompts_add_below(const char *input, float x, float edge, float size);
void prompts_clear(void);
void prompts_add(const char *input, float x, float y, float size);
void prompts_add_picture(const char *name, float x, float y, float size, float strength);
void prompts_add_caption(const char *text, float x, float y, float width, float height, bool plate);
void prompts_add_frame(float x, float y, float width, float height, float line);
void prompts_add_lines(const char *text, float left, float top, float line);
void prompts_add_faint(const char *input, float x, float y, float size);
void prompts_add_curve(const float *heights, const Uint32 *colors, int number, float goal);
SDL_Surface *prompts_picture(const char *name);
void prompts_forget(void);
void prompts_report(void);

#if defined(_WIN32) || defined(SR_PORTABLE)
#include <d3d9.h>

void prompts_use(IDirect3DDevice9 *device);
void prompts_draw(IDirect3DDevice9 *device);
IDirect3DDevice9 *prompts_device(void);
void prompts_set_states(IDirect3DDevice9 *device);
IDirect3DTexture9 *prompts_texture(IDirect3DDevice9 *device, const char *name);
IDirect3DTexture9 *prompts_upload(IDirect3DDevice9 *device, SDL_Surface *surface);
#endif

#endif
