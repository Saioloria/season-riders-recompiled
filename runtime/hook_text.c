#include "engine.h"
#include "font_pictures.h"
#include "guest.h"
#include "hooks.h"
#include "log.h"
#include "options.h"
#include "settings.h"
#include "view.h"

#include <string.h>

#define DRAWN_TEXT 8
#define SCALE 0x20
#define COMIC "CCJoeMad_SW_12"
#define PLAIN "Arial_14"

static uint32_t lettering(uint32_t font, bool may_load)
{
    static uint32_t plain;
    static bool asked;
    if (options.original || !settings.plain_letters || strcmp(view_name(font), COMIC))
        return font;
    if (!asked && may_load) {
        asked = true;
        plain = engine_font(PLAIN);
        log_line("speech bubbles: %s", plain ? "normal letters" : "the game has no other font");
    }
    return plain ? plain : font;
}

void hook_draw_text(void)
{
    uint32_t own = g_ecx, font = lettering(own, false);
    font_pictures_draw(font, MEM32(g_esp + DRAWN_TEXT), MEMF(g_esp + SCALE));
    g_ecx = font;
    if (font == own)
        lifted_draw_text();
    else
        font_pictures_draw_with(font, lifted_draw_text);
}

void hook_measure_line(void)
{
    g_ecx = lettering(g_ecx, true);
    font_pictures_prepare(g_ecx);
    lifted_measure_line();
}

void hook_measure_text(void)
{
    g_ecx = lettering(g_ecx, true);
    font_pictures_prepare(g_ecx);
    lifted_measure_text();
}
