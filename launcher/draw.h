#ifndef SR_LAUNCHER_DRAW_H
#define SR_LAUNCHER_DRAW_H

#include "gl.h"

#define STAGE_WIDTH 1280.0f
#define STAGE_HEIGHT 720.0f

typedef enum { FONT_TITLE, FONT_TEXT, FONT_BOLD, FONTS } font_t;
typedef enum { ALIGN_LEFT, ALIGN_CENTER, ALIGN_RIGHT } align_t;

bool draw_start(void);
void draw_begin(int width, int height, SDL_FRect stage);
void draw_end(void);
void draw_look(float opacity, float size);
void draw_box(SDL_FRect area, float radius, float border, SDL_FColor color);
void draw_shadow(SDL_FRect area, float soft, SDL_FColor color);
void draw_picture(const texture_t *texture, SDL_FRect area, SDL_FColor color);
void draw_prompt(const char *name, float x, float y, float size, float opacity);
float draw_text_width(font_t font, float size, const char *text);
float draw_text(font_t font, float size, float x, float baseline, align_t align, SDL_FColor color, const char *text);
void draw_label(font_t font, float size, SDL_FRect area, align_t align, SDL_FColor color, const char *text);
float draw_paragraph(font_t font, float size, float x, float baseline, float width, SDL_FColor color, const char *text);
SDL_FColor draw_faded(SDL_FColor color, float opacity);

#endif
