#ifndef SR_LAUNCHER_DRAW_H
#define SR_LAUNCHER_DRAW_H

#include "gl.h"

#define STAGE_WIDTH 1280.0f
#define STAGE_HEIGHT 720.0f

typedef enum { FONT_TEXT, FONT_BOLD, FONT_TITLE, FONTS } font_t;
typedef enum { ALIGN_LEFT, ALIGN_CENTER, ALIGN_RIGHT } align_t;

bool draw_start(void);
void draw_begin(int width, int height, SDL_FRect stage);
void draw_end(void);
void draw_move(float x);
void draw_fade(float opacity);
void draw_clip(float top, float bottom, float soft_top, float soft_bottom);
void draw_box(SDL_FRect area, SDL_FColor color);
void draw_picture(const texture_t *texture, SDL_FRect area, SDL_FColor color);
void draw_part(const texture_t *texture, SDL_FRect area, SDL_FRect part, SDL_FColor color);
void draw_turned(const texture_t *texture, SDL_FRect area, SDL_FPoint pivot, float angle, SDL_FColor color);
void draw_prompt(const char *name, float x, float y, float size, float opacity);
void draw_forget_prompts(void);
float draw_text_width(font_t font, float size, const char *text);
float draw_text(font_t font, float size, float x, float baseline, align_t align, SDL_FColor color, const char *text);
float draw_fitting(font_t font, float size, float x, float baseline, float width, align_t align, SDL_FColor color, const char *text);
float draw_paragraph(font_t font, float size, float x, float baseline, float width, float line, SDL_FColor color, const char *text);
SDL_FColor draw_color(const char *hex, float opacity);
SDL_FColor draw_mix(SDL_FColor from, SDL_FColor to, float amount);

#endif
