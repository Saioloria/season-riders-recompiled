#include "font_pictures.h"
#include "hooks.h"

#define TEXT 8
#define SCALE 0x20

void hook_draw_text(void)
{
    font_pictures_draw(g_ecx, MEM32(g_esp + TEXT), MEMF(g_esp + SCALE));
    lifted_draw_text();
}

void hook_measure_line(void)
{
    font_pictures_prepare(g_ecx);
    lifted_measure_line();
}

void hook_measure_text(void)
{
    font_pictures_prepare(g_ecx);
    lifted_measure_text();
}
