#define COBJMACROS
#include "loading.h"

#include <SDL3/SDL.h>
#include <stdio.h>

#include "display.h"
#include "log.h"
#include "options.h"
#include "paint.h"
#include "prompts.h"
#include "render9.h"
#include "words.h"

#define PATIENCE 300u
#define SHORTEST 700u
#define LEAN 0.1228f
#define TRACK 0xFF262C40
#define SECOND_LINE 0xFFB4BCCB

static void slanted(float left, float top, float width, float height, D3DCOLOR color)
{
    const float lean = height * LEAN;
    const corner_t corners[] = {{left, top}, {left + width, top}, {left + width + lean, top + height}, {left + lean, top + height}};
    if (width >= 1.0f)
        paint_shape(corners, 4, color);
}

static void draw(IDirect3DDevice9 *device, float share)
{
    char percent[16];
    RECT area = {0};
    display_area(&area);
    const float width = (float)area.right, height = (float)area.bottom, wide = SDL_min(width * 0.7f, height * 0.8f), left = (width - wide) / 2.0f, line = height * 0.055f, middle = height * 0.5f, thick = height * 0.022f;
    snprintf(percent, sizeof percent, "%d %%", (int)(share * 100.0f));
    IDirect3DDevice9_BeginScene(device);
    IDirect3DDevice9_Clear(device, 0, NULL, D3DCLEAR_TARGET, 0xFF000000, 1.0f, 0);
    if (paint_begin()) {
        paint_text(word(WORD_SHADERS), left, middle - line * 1.5f, wide, line, false);
        slanted(left, middle, wide, thick, TRACK);
        slanted(left, middle, wide * share, thick, paint_season());
        paint_text(percent, left, middle + thick * 1.4f, wide, line * 0.8f, false);
        paint_text_in(word(WORD_SHADERS_ONCE), left, middle + thick * 1.4f + line * 0.9f, wide, line * 0.7f, SECOND_LINE);
        paint_end();
    }
    IDirect3DDevice9_EndScene(device);
}

void loading_shaders(IDirect3DDevice9 *device, loading_show_t show)
{
    const Uint64 start = SDL_GetTicks();
    int all = 0, ready = render9_prepare(device, &all), before = ready;
    Uint64 shown = 0;
    float share = 0.0f;
    bool saved = false;
    prompts_use(device);
    while (ready < all || (shown && SDL_GetTicks() - shown < SHORTEST)) {
        const Uint64 now = SDL_GetTicks();
        if (now - start >= PATIENCE) {
            const float wanted = all > before ? (float)(ready - before) / (float)(all - before) : 1.0f;
            shown = shown ? shown : now;
            share += (wanted - share) * 0.25f;
            draw(device, SDL_clamp(share, 0.0f, 1.0f));
            show(device, !saved && share > 0.5f);
            saved |= share > 0.5f;
            SDL_PumpEvents();
        }
        SDL_Delay(shown ? 10 : 2);
        ready = render9_prepare(NULL, &all);
    }
    if (all > before)
        log_line("shaders: %d prepared in %llu ms%s", all - before, (unsigned long long)(SDL_GetTicks() - start), shown ? ", with a bar" : "");
}
