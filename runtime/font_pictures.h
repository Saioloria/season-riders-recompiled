#ifndef SR_FONT_PICTURES_H
#define SR_FONT_PICTURES_H

#include <stdbool.h>
#include <stdint.h>

const char *font_pictures_symbol(const char *function);
void font_pictures_update(void);
void font_pictures_prepare(uint32_t font);
float font_pictures_width(uint32_t text);
void font_pictures_draw(uint32_t font, uint32_t text, float scale);
void font_pictures_draw_with(uint32_t font, void (*draw)(void));

#endif
