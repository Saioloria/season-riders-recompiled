#include "caption.h"

#include <math.h>
#include <string.h>

#include "prompt_files.h"

#pragma warning(push, 0)
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#pragma warning(pop)

#define FONT "Sansita_Bold"
#define LETTER_SHARE 0.62f
#define LETTERS 96
#define PLATE_ALPHA 224

static stbtt_fontinfo font;

static bool load(void)
{
    static bool tried, ok;
    for (int i = 0; !tried && prompt_files[i].name; i++)
        if (!strcmp(prompt_files[i].name, FONT))
            ok = stbtt_InitFont(&font, prompt_files[i].data, stbtt_GetFontOffsetForIndex(prompt_files[i].data, 0)) != 0;
    tried = true;
    return ok;
}

static float measure(const Uint32 *letters, int count, float scale)
{
    int advance, bearing, width = 0;
    for (int i = 0; i < count; i++) {
        stbtt_GetCodepointHMetrics(&font, (int)letters[i], &advance, &bearing);
        width += advance + (i + 1 < count ? stbtt_GetCodepointKernAdvance(&font, (int)letters[i], (int)letters[i + 1]) : 0);
    }
    return (float)width * scale;
}

static void fill_plate(SDL_Surface *surface)
{
    int cut = surface->h / 5;
    for (int y = 0; y < surface->h; y++)
        for (int x = 0; x < surface->w; x++) {
            bool outside = x + y < cut || (surface->w - 1 - x) + (surface->h - 1 - y) < cut;
            Uint8 *pixel = (Uint8 *)surface->pixels + y * surface->pitch + x * 4;
            pixel[0] = 24;
            pixel[1] = 13;
            pixel[2] = 10;
            pixel[3] = outside ? 0 : PLATE_ALPHA;
        }
}

static void put(SDL_Surface *surface, const Uint8 *mask, int width, int height, int left, int top)
{
    for (int y = SDL_max(0, -top); y < height && top + y < surface->h; y++)
        for (int x = SDL_max(0, -left); x < width && left + x < surface->w; x++) {
            Uint8 *pixel = (Uint8 *)surface->pixels + (top + y) * surface->pitch + (left + x) * 4;
            float strength = (float)mask[y * width + x] / 255.0f, under = (float)pixel[3] / 255.0f * (1.0f - strength), total = strength + under;
            if (strength <= 0.0f)
                continue;
            for (int c = 0; c < 3; c++)
                pixel[c] = (Uint8)((255.0f * strength + (float)pixel[c] * under) / total + 0.5f);
            pixel[3] = (Uint8)(total * 255.0f + 0.5f);
        }
}

SDL_Surface *caption_draw(const char *text, int width, int height, bool plate)
{
    Uint32 letters[LETTERS];
    int count = 0, ascent, descent, gap;
    if (!load() || width < 1 || height < 1)
        return NULL;
    for (Uint32 letter; count < LETTERS && (letter = SDL_StepUTF8(&text, NULL)) != 0;)
        letters[count++] = letter;
    float scale = stbtt_ScaleForPixelHeight(&font, (float)height * LETTER_SHARE), room = (float)width - (float)height * 0.4f;
    float wide = measure(letters, count, scale);
    if (wide > room) {
        scale *= room / wide;
        wide = room;
    }
    SDL_Surface *surface = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_ARGB8888);
    if (!surface)
        return NULL;
    memset(surface->pixels, 0, (size_t)surface->pitch * (size_t)height);
    if (plate)
        fill_plate(surface);
    stbtt_GetFontVMetrics(&font, &ascent, &descent, &gap);
    float x = ((float)width - wide) / 2.0f, baseline = ((float)height + (float)(ascent + descent) * scale) / 2.0f;
    for (int i = 0; i < count; i++) {
        int w, h, left, top, advance, bearing;
        float part = x - floorf(x);
        Uint8 *mask = stbtt_GetCodepointBitmapSubpixel(&font, scale, scale, part, 0.0f, (int)letters[i], &w, &h, &left, &top);
        if (mask)
            put(surface, mask, w, h, (int)floorf(x) + left, (int)(baseline + 0.5f) + top);
        stbtt_FreeBitmap(mask, NULL);
        stbtt_GetCodepointHMetrics(&font, (int)letters[i], &advance, &bearing);
        x += (float)(advance + (i + 1 < count ? stbtt_GetCodepointKernAdvance(&font, (int)letters[i], (int)letters[i + 1]) : 0)) * scale;
    }
    return surface;
}
