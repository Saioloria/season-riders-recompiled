#include "caption.h"

#include <math.h>
#include <string.h>

#include "prompt_files.h"
#include "spacing.h"

#pragma warning(push, 0)
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#pragma warning(pop)

#define FONT "Sansita_Bold"
#define LETTER_SHARE 0.62f
#define LETTERS 96
#define PLATE_ALPHA 224
#define LINE_SHARE 0.86f
#define LINES_PLATE 0xA00A0D18

static stbtt_fontinfo font;
static const Uint32 inks[] = {0xFFFFFF, 0x7ADB8A, 0xF5CE55, 0xFF5C5C, 0xFFFFFF};

static bool load(void)
{
    static bool tried, ok;
    for (int i = 0; !tried && prompt_files[i].name; i++)
        if (!strcmp(prompt_files[i].name, FONT))
            ok = stbtt_InitFont(&font, prompt_files[i].data, stbtt_GetFontOffsetForIndex(prompt_files[i].data, 0)) != 0;
    tried = true;
    return ok;
}

static bool is_ink(Uint32 letter)
{
    return letter < SDL_arraysize(inks);
}

static float measure(const Uint32 *letters, int count, float scale)
{
    int advance, bearing, width = 0;
    for (int i = 0; i < count; i++) {
        if (is_ink(letters[i]))
            continue;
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

static void put(SDL_Surface *surface, const Uint8 *mask, int width, int height, int left, int top, Uint32 ink)
{
    for (int y = SDL_max(0, -top); y < height && top + y < surface->h; y++)
        for (int x = SDL_max(0, -left); x < width && left + x < surface->w; x++) {
            Uint8 *pixel = (Uint8 *)surface->pixels + (top + y) * surface->pitch + (left + x) * 4;
            float strength = (float)mask[y * width + x] / 255.0f, under = (float)pixel[3] / 255.0f * (1.0f - strength), total = strength + under;
            if (strength <= 0.0f)
                continue;
            for (int c = 0; c < 3; c++)
                pixel[c] = (Uint8)(((float)(ink >> c * 8 & 255) * strength + (float)pixel[c] * under) / total + 0.5f);
            pixel[3] = (Uint8)(total * 255.0f + 0.5f);
        }
}

static int take_line(const char **text, Uint32 *letters)
{
    int count = 0;
    for (Uint32 letter; **text && **text != '\n';) {
        letter = SDL_StepUTF8(text, NULL);
        if (count < LETTERS)
            letters[count++] = letter;
    }
    if (**text == '\n')
        ++*text;
    return count;
}

static void put_line(SDL_Surface *surface, const Uint32 *letters, int count, float scale, float x, float baseline)
{
    Uint32 ink = inks[0];
    for (int i = 0; i < count; i++) {
        if (is_ink(letters[i])) {
            ink = inks[letters[i]];
            continue;
        }
        int w, h, left, top, advance, bearing;
        float part = x - floorf(x);
        Uint8 *mask = stbtt_GetCodepointBitmapSubpixel(&font, scale, scale, part, 0.0f, (int)letters[i], &w, &h, &left, &top);
        if (mask)
            put(surface, mask, w, h, (int)floorf(x) + left, (int)(baseline + 0.5f) + top, ink);
        stbtt_FreeBitmap(mask, NULL);
        stbtt_GetCodepointHMetrics(&font, (int)letters[i], &advance, &bearing);
        x += (float)(advance + (i + 1 < count ? stbtt_GetCodepointKernAdvance(&font, (int)letters[i], (int)letters[i + 1]) : 0)) * scale;
    }
}

static SDL_Surface *empty(int width, int height)
{
    SDL_Surface *surface = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_ARGB8888);
    if (surface)
        memset(surface->pixels, 0, (size_t)surface->pitch * (size_t)height);
    return surface;
}

float caption_width(const char *text, float height)
{
    Uint32 letters[LETTERS];
    if (!load())
        return 0.0f;
    int count = take_line(&text, letters);
    float letter = height * LETTER_SHARE;
    return ceilf(measure(letters, count, stbtt_ScaleForPixelHeight(&font, letter)) + letter * GAP_BETWEEN * 2.0f);
}

SDL_Surface *caption_draw_lines(const char *text, int line)
{
    Uint32 letters[LETTERS];
    int ascent, descent, gap, lines = 0;
    float wide = 0.0f, border = (float)line * 0.35f;
    if (!load() || line < 1)
        return NULL;
    float scale = stbtt_ScaleForPixelHeight(&font, (float)line * LINE_SHARE);
    for (const char *at = text; *at; lines++) {
        int count = take_line(&at, letters);
        wide = SDL_max(wide, measure(letters, count, scale));
    }
    SDL_Surface *surface = lines ? empty((int)(wide + border * 2.0f + 1.0f), lines * line + (int)border) : NULL;
    if (!surface)
        return NULL;
    SDL_FillSurfaceRect(surface, NULL, LINES_PLATE);
    stbtt_GetFontVMetrics(&font, &ascent, &descent, &gap);
    for (int i = 0; *text; i++) {
        int count = take_line(&text, letters);
        put_line(surface, letters, count, scale, border, border / 2.0f + (float)(i * line) + ((float)line + (float)(ascent + descent) * scale) / 2.0f);
    }
    return surface;
}

SDL_Surface *caption_draw(const char *text, int width, int height, bool plate)
{
    Uint32 letters[LETTERS];
    int ascent, descent, gap;
    if (!load() || width < 1 || height < 1)
        return NULL;
    int count = take_line(&text, letters);
    float scale = stbtt_ScaleForPixelHeight(&font, (float)height * LETTER_SHARE), room = (float)width - (float)height * 0.4f;
    float wide = measure(letters, count, scale);
    if (wide > room) {
        scale *= room / wide;
        wide = room;
    }
    SDL_Surface *surface = empty(width, height);
    if (!surface)
        return NULL;
    if (plate)
        fill_plate(surface);
    stbtt_GetFontVMetrics(&font, &ascent, &descent, &gap);
    put_line(surface, letters, count, scale, ((float)width - wide) / 2.0f, ((float)height + (float)(ascent + descent) * scale) / 2.0f);
    return surface;
}
