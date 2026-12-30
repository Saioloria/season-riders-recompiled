#ifndef SR_PAINT_H
#define SR_PAINT_H

#include <d3d9.h>
#include <stdbool.h>

#define PAINT_CORNERS 12

typedef struct {
    float x, y;
} corner_t;

bool paint_begin(void);
void paint_shape(const corner_t *corners, int count, D3DCOLOR color);
void paint_picture(const char *name, float x, float y, float size, D3DCOLOR color);
void paint_text(const char *text, float x, float y, float width, float height, bool plate);
void paint_text_in(const char *text, float x, float y, float width, float height, D3DCOLOR color);
D3DCOLOR paint_season(void);
void paint_end(void);

#endif
