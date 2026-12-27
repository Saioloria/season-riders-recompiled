#include "draw.h"

#include <string.h>

#include "log.h"
#include "pictures.h"
#include "prompts.h"

#pragma warning(push, 0)
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h"
#pragma warning(pop)

#define ATLAS 2048
#define GLYPHS 4096
#define VERTICES 6144
#define PROMPTS 96

typedef struct {
    float place[2], from[2], tint[4], kind;
} vertex_t;

typedef struct {
    unsigned key;
    short x, y, width, height, left, top;
} glyph_t;

typedef struct {
    char name[32];
    texture_t texture;
} prompt_picture_t;

typedef enum { KIND_BOX, KIND_TEXT, KIND_PICTURE } kind_t;

static const char *const font_files[FONTS] = {"Sansita-Regular.ttf", "Sansita-Bold.ttf", "Sansita-ExtraBold.ttf"};
static stbtt_fontinfo fonts[FONTS];
static texture_t atlas;
static glyph_t glyphs[GLYPHS];
static int glyph_count, pen_x, pen_y, row_height;
static vertex_t vertices[VERTICES];
static int vertex_count;
static const texture_t *bound;
static GLuint program, vertex_array, vertex_buffer;
static SDL_FRect stage;
static float scale, opacity = 1.0f, shift;
static prompt_picture_t prompts[PROMPTS];

static void clear_atlas(void)
{
    static const Uint8 nothing[ATLAS * ATLAS] = {0};
    glyph_count = pen_x = pen_y = row_height = 0;
    glBindTexture(GL_TEXTURE_2D, atlas.id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, gl_old ? GL_ALPHA8 : GL_R8, ATLAS, ATLAS, 0, gl_old ? GL_ALPHA : GL_RED, GL_UNSIGNED_BYTE, nothing);
}

bool draw_start(void)
{
    static const int sizes[] = {2, 2, 4, 1};
    size_t offset = 0;
    for (int i = 0; i < FONTS; i++) {
        size_t size;
        const unsigned char *data = pictures_read(font_files[i], &size);
        if (!data || !stbtt_InitFont(&fonts[i], data, 0)) {
            log_line("cannot read the font %s", font_files[i]);
            return false;
        }
    }
    program = gl_program("flat.vert", "flat.frag");
    gl.GenVertexArrays(1, &vertex_array);
    gl.GenBuffers(1, &vertex_buffer);
    gl.BindVertexArray(vertex_array);
    gl.BindBuffer(GL_ARRAY_BUFFER, vertex_buffer);
    for (GLuint i = 0; i < SDL_arraysize(sizes); i++) {
        gl.EnableVertexAttribArray(i);
        gl.VertexAttribPointer(i, sizes[i], GL_FLOAT, GL_FALSE, sizeof(vertex_t), (const void *)offset);
        offset += (size_t)sizes[i] * sizeof(float);
    }
    glGenTextures(1, &atlas.id);
    atlas.width = atlas.height = ATLAS;
    clear_atlas();
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    if (!gl_old)
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_A, GL_RED);
    return program != 0;
}

static void flush(void)
{
    if (vertex_count) {
        gl_bind("picture", 0, bound ? bound : &atlas);
        gl.BufferData(GL_ARRAY_BUFFER, vertex_count * (GLsizeiptr)sizeof(vertex_t), vertices, GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, vertex_count);
    }
    vertex_count = 0;
    bound = NULL;
}

void draw_begin(int width, int height, SDL_FRect place)
{
    const float window[] = {(float)width, (float)height};
    stage = place;
    scale = place.w / STAGE_WIDTH;
    bound = NULL;
    gl.BindFramebuffer(GL_FRAMEBUFFER, gl_window);
    glViewport(0, 0, width, height);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    gl_use(program);
    gl_numbers("window", 2, 1, window);
    gl.BindVertexArray(vertex_array);
    gl.BindBuffer(GL_ARRAY_BUFFER, vertex_buffer);
    draw_move(0.0f);
    draw_fade(1.0f);
    draw_clip(0, 0, 0, 0);
}

void draw_end(void)
{
    flush();
    glDisable(GL_BLEND);
}

void draw_move(float x)
{
    shift = x;
}

void draw_fade(float new_opacity)
{
    opacity = new_opacity;
}

void draw_clip(float top, float bottom, float soft_top, float soft_bottom)
{
    const float clip[] = {stage.y + top * scale, stage.y + bottom * scale, SDL_max(soft_top * scale, 0.5f), SDL_max(soft_bottom * scale, 0.5f)}, none[4] = {0};
    flush();
    gl_numbers("clip", 4, 1, bottom > top ? clip : none);
}

SDL_FColor draw_color(const char *hex, float a)
{
    unsigned value = SDL_strtoul(hex + 1, NULL, 16);
    return (SDL_FColor){(float)(value >> 16 & 255) / 255.0f, (float)(value >> 8 & 255) / 255.0f, (float)(value & 255) / 255.0f, a};
}

SDL_FColor draw_mix(SDL_FColor from, SDL_FColor to, float amount)
{
    return (SDL_FColor){from.r + (to.r - from.r) * amount, from.g + (to.g - from.g) * amount, from.b + (to.b - from.b) * amount, from.a + (to.a - from.a) * amount};
}

static SDL_FPoint to_window(float x, float y)
{
    return (SDL_FPoint){stage.x + (x + shift) * scale, stage.y + y * scale};
}

static void quad(const texture_t *texture, const SDL_FPoint corners[4], SDL_FRect from, SDL_FColor color, kind_t kind)
{
    static const int order[6] = {0, 1, 2, 1, 3, 2};
    if (opacity * color.a <= 0.002f)
        return;
    if ((texture && bound && texture != bound) || vertex_count + 6 > VERTICES)
        flush();
    if (texture)
        bound = texture;
    for (int i = 0; i < 6; i++) {
        int k = order[i];
        vertices[vertex_count++] = (vertex_t){{corners[k].x, corners[k].y}, {from.x + from.w * (float)(k % 2), from.y + from.h * (float)(k / 2)},
                                              {color.r, color.g, color.b, color.a * opacity}, (float)kind};
    }
}

static void upright(const texture_t *texture, SDL_FRect area, SDL_FRect from, SDL_FColor color, kind_t kind)
{
    SDL_FPoint start = to_window(area.x, area.y), end = to_window(area.x + area.w, area.y + area.h);
    const SDL_FPoint corners[4] = {start, {end.x, start.y}, {start.x, end.y}, end};
    quad(texture, corners, from, color, kind);
}

void draw_box(SDL_FRect area, SDL_FColor color)
{
    upright(NULL, area, (SDL_FRect){0, 0, 1, 1}, color, KIND_BOX);
}

void draw_part(const texture_t *texture, SDL_FRect area, SDL_FRect part, SDL_FColor color)
{
    if (texture->id)
        upright(texture, area, part, color, KIND_PICTURE);
}

void draw_picture(const texture_t *texture, SDL_FRect area, SDL_FColor color)
{
    draw_part(texture, area, (SDL_FRect){0, 0, 1, 1}, color);
}

void draw_turned(const texture_t *texture, SDL_FRect area, SDL_FPoint pivot, float angle, SDL_FColor color)
{
    float c = SDL_cosf(angle), s = SDL_sinf(angle);
    SDL_FPoint corners[4];
    if (!texture->id)
        return;
    for (int i = 0; i < 4; i++) {
        float x = area.x + area.w * (float)(i % 2) - pivot.x, y = area.y + area.h * (float)(i / 2) - pivot.y;
        corners[i] = to_window(pivot.x + x * c - y * s, pivot.y + x * s + y * c);
    }
    quad(texture, corners, (SDL_FRect){0, 0, 1, 1}, color, KIND_PICTURE);
}

static const texture_t *prompt_texture(const char *name)
{
    int i = 0;
    while (i < PROMPTS && prompts[i].name[0] && strcmp(prompts[i].name, name))
        i++;
    if (i == PROMPTS)
        return NULL;
    if (!prompts[i].name[0]) {
        SDL_strlcpy(prompts[i].name, name, sizeof prompts[i].name);
        SDL_Surface *picture = prompts_picture(name);
        SDL_Surface *surface = picture ? SDL_ConvertSurface(picture, SDL_PIXELFORMAT_ABGR8888) : NULL;
        flush();
        if (surface)
            gl_upload(&prompts[i].texture, surface, true);
        SDL_DestroySurface(surface);
        SDL_DestroySurface(picture);
    }
    return prompts[i].texture.id ? &prompts[i].texture : NULL;
}

void draw_forget_prompts(void)
{
    flush();
    for (int i = 0; i < PROMPTS; i++) {
        gl_forget(&prompts[i].texture);
        prompts[i].name[0] = 0;
    }
}

void draw_prompt(const char *name, float x, float y, float size, float amount)
{
    const texture_t *texture = prompt_texture(name);
    if (texture)
        draw_picture(texture, (SDL_FRect){x - size / 2, y - size / 2, size, size}, (SDL_FColor){1, 1, 1, amount});
}

static const glyph_t *find_glyph(font_t font, int size, int letter)
{
    unsigned key = (unsigned)font << 30 | (unsigned)size << 21 | (unsigned)letter;
    for (int i = 0; i < glyph_count; i++)
        if (glyphs[i].key == key)
            return &glyphs[i];
    float factor = stbtt_ScaleForMappingEmToPixels(&fonts[font], (float)size);
    int width = 0, height = 0, left = 0, top = 0;
    unsigned char *pixels = stbtt_GetCodepointBitmap(&fonts[font], factor, factor, letter, &width, &height, &left, &top);
    if (pen_x + width + 2 > ATLAS) {
        pen_x = 0;
        pen_y += row_height;
        row_height = 0;
    }
    if (pen_y + height + 2 > ATLAS || glyph_count == GLYPHS) {
        flush();
        clear_atlas();
    }
    glyph_t *glyph = &glyphs[glyph_count++];
    *glyph = (glyph_t){key, (short)pen_x, (short)pen_y, (short)width, (short)height, (short)left, (short)top};
    if (pixels) {
        gl.ActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, atlas.id);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexSubImage2D(GL_TEXTURE_2D, 0, pen_x, pen_y, width, height, gl_old ? GL_ALPHA : GL_RED, GL_UNSIGNED_BYTE, pixels);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        stbtt_FreeBitmap(pixels, NULL);
    }
    pen_x += width + 2;
    row_height = SDL_max(row_height, height + 2);
    return glyph;
}

static float advance(font_t font, float size, int letter, int next)
{
    int width, bearing;
    stbtt_GetCodepointHMetrics(&fonts[font], letter, &width, &bearing);
    if (next)
        width += stbtt_GetCodepointKernAdvance(&fonts[font], letter, next);
    return (float)width * stbtt_ScaleForMappingEmToPixels(&fonts[font], size);
}

static float measure(font_t font, float size, const char *text, size_t length)
{
    float width = 0.0f;
    const char *end = text + length;
    while (text < end && *text) {
        int letter = (int)SDL_StepUTF8(&text, NULL);
        const char *peek = text;
        width += advance(font, size, letter, text < end && *text ? (int)SDL_StepUTF8(&peek, NULL) : 0);
    }
    return width;
}

float draw_text_width(font_t font, float size, const char *text)
{
    return measure(font, size, text, strlen(text));
}

static void write_line(font_t font, float size, float x, float baseline, SDL_FColor color, const char *text, size_t length)
{
    int pixels = (int)(size * scale + 0.5f);
    SDL_FPoint start = to_window(x, baseline);
    const char *end = text + length;
    float pen = start.x, line = SDL_roundf(start.y);
    while (text < end && *text) {
        int letter = (int)SDL_StepUTF8(&text, NULL);
        const char *peek = text;
        const glyph_t *glyph = find_glyph(font, pixels, letter);
        float left = SDL_roundf(pen) + glyph->left, top = line + glyph->top, right = left + glyph->width, bottom = top + glyph->height;
        const SDL_FPoint corners[4] = {{left, top}, {right, top}, {left, bottom}, {right, bottom}};
        SDL_FRect from = {(float)glyph->x / ATLAS, (float)glyph->y / ATLAS, (float)glyph->width / ATLAS, (float)glyph->height / ATLAS};
        if (glyph->width)
            quad(&atlas, corners, from, color, KIND_TEXT);
        pen += advance(font, (float)pixels, letter, text < end && *text ? (int)SDL_StepUTF8(&peek, NULL) : 0);
    }
}

float draw_text(font_t font, float size, float x, float baseline, align_t align, SDL_FColor color, const char *text)
{
    float width = draw_text_width(font, size, text);
    x -= align == ALIGN_CENTER ? width / 2 : align == ALIGN_RIGHT ? width : 0.0f;
    write_line(font, size, x, baseline, color, text, strlen(text));
    return width;
}

float draw_fitting(font_t font, float size, float x, float baseline, float width, align_t align, SDL_FColor color, const char *text)
{
    float needed = draw_text_width(font, size, text);
    return draw_text(font, needed > width ? size * width / needed : size, x, baseline, align, color, text);
}

float draw_paragraph(font_t font, float size, float x, float baseline, float width, float line, SDL_FColor color, const char *text)
{
    float top = baseline;
    while (*text) {
        size_t length = 0, fits = 0;
        for (;;) {
            size_t word = length + strcspn(text + length, " \n");
            if (fits && measure(font, size, text, word) > width)
                break;
            fits = word;
            if (text[word] != ' ')
                break;
            length = word + 1;
        }
        write_line(font, size, x, baseline, color, text, fits);
        baseline += line;
        text += fits;
        if (*text == ' ' || *text == '\n')
            text++;
    }
    return baseline - top;
}
