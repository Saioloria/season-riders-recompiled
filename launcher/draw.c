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
#define CAPITAL 0.35f
#define LINE 1.36f

typedef struct {
    float place[2], from[2], tint[4], box[4], style[2];
} vertex_t;

typedef struct {
    unsigned key;
    short x, y, width, height, left, top;
} glyph_t;

typedef struct {
    char name[32];
    texture_t texture;
} prompt_picture_t;

enum { KIND_BOX, KIND_TEXT, KIND_PICTURE };

static const char *const font_files[FONTS] = {"Marcellus-Regular.ttf", "AlegreyaSans-Medium.ttf", "AlegreyaSans-Bold.ttf"};
static stbtt_fontinfo fonts[FONTS];
static texture_t atlas, white;
static glyph_t glyphs[GLYPHS];
static int glyph_count, pen_x, pen_y, row_height;
static vertex_t vertices[VERTICES];
static int vertex_count;
static const texture_t *bound;
static GLuint program, vertex_array, vertex_buffer;
static SDL_FRect stage;
static float scale, opacity = 1.0f, enlarge = 1.0f;
static prompt_picture_t prompts[PROMPTS];

static void clear_atlas(void)
{
    static const Uint8 nothing[ATLAS * ATLAS] = {0};
    glyph_count = pen_x = pen_y = row_height = 0;
    glBindTexture(GL_TEXTURE_2D, atlas.id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, ATLAS, ATLAS, 0, GL_RED, GL_UNSIGNED_BYTE, nothing);
}

bool draw_start(void)
{
    static const int sizes[] = {2, 2, 4, 4, 2};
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
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_A, GL_RED);
    return program != 0;
}

static void flush(void)
{
    if (vertex_count) {
        gl_bind("picture", 0, bound ? bound : &white);
        gl.BufferData(GL_ARRAY_BUFFER, vertex_count * (GLsizeiptr)sizeof(vertex_t), vertices, GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, vertex_count);
    }
    vertex_count = 0;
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
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    gl_use(program);
    gl_numbers("window", 2, 1, window);
    gl.BindVertexArray(vertex_array);
    gl.BindBuffer(GL_ARRAY_BUFFER, vertex_buffer);
    draw_look(1.0f, 1.0f);
}

void draw_end(void)
{
    flush();
    glDisable(GL_BLEND);
}

void draw_look(float new_opacity, float size)
{
    opacity = new_opacity;
    enlarge = size;
}

SDL_FColor draw_faded(SDL_FColor color, float amount)
{
    color.a *= amount;
    return color;
}

static SDL_FRect to_window(SDL_FRect area)
{
    const float x = STAGE_WIDTH / 2, y = STAGE_HEIGHT / 2;
    return (SDL_FRect){stage.x + (x + (area.x - x) * enlarge) * scale, stage.y + (y + (area.y - y) * enlarge) * scale,
                       area.w * scale * enlarge, area.h * scale * enlarge};
}

static void quad(const texture_t *texture, SDL_FRect area, SDL_FRect from, SDL_FColor color, const float box[4], int kind,
                 float soft)
{
    static const float corners[6][2] = {{0, 0}, {1, 0}, {0, 1}, {1, 0}, {1, 1}, {0, 1}};
    if ((texture && bound && texture != bound) || vertex_count + 6 > VERTICES) {
        flush();
        bound = NULL;
    }
    if (texture)
        bound = texture;
    for (int i = 0; i < 6; i++) {
        float x = corners[i][0], y = corners[i][1];
        vertices[vertex_count++] = (vertex_t){
            {area.x + area.w * x, area.y + area.h * y}, {from.x + from.w * x, from.y + from.h * y},
            {color.r, color.g, color.b, color.a * opacity}, {box[0], box[1], box[2], box[3]}, {(float)kind, soft}};
    }
}

static void box(SDL_FRect area, float radius, float border, float soft, SDL_FColor color)
{
    SDL_FRect place = to_window(area);
    float margin = 1.0f + soft, half_width = place.w / 2, half_height = place.h / 2;
    const float shape[] = {half_width, half_height, SDL_min(radius * scale * enlarge, half_height), border};
    SDL_FRect outer = {place.x - margin, place.y - margin, place.w + margin * 2, place.h + margin * 2};
    SDL_FRect from = {-half_width - margin, -half_height - margin, outer.w, outer.h};
    quad(NULL, outer, from, color, shape, KIND_BOX, soft);
}

void draw_box(SDL_FRect area, float radius, float border, SDL_FColor color)
{
    box(area, radius, border ? SDL_max(border * scale, 1.0f) : 0.0f, 0.0f, color);
}

void draw_shadow(SDL_FRect area, float soft, SDL_FColor color)
{
    box(area, soft, 0.0f, soft * scale, color);
}

void draw_picture(const texture_t *texture, SDL_FRect area, SDL_FColor color)
{
    static const float none[4] = {0};
    quad(texture, to_window(area), (SDL_FRect){0, 0, 1, 1}, color, none, KIND_PICTURE, 0.0f);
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
    float factor = stbtt_ScaleForPixelHeight(&fonts[font], (float)size);
    int width, height, left, top;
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
        glTexSubImage2D(GL_TEXTURE_2D, 0, pen_x, pen_y, width, height, GL_RED, GL_UNSIGNED_BYTE, pixels);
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
    return (float)width * stbtt_ScaleForPixelHeight(&fonts[font], size);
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
    static const float none[4] = {0};
    int pixels = (int)(size * scale + 0.5f);
    SDL_FRect start = to_window((SDL_FRect){x, baseline, 0, 0});
    const char *end = text + length;
    float pen = start.x, line = SDL_roundf(start.y);
    while (text < end && *text) {
        int letter = (int)SDL_StepUTF8(&text, NULL);
        const char *peek = text;
        const glyph_t *glyph = find_glyph(font, pixels, letter);
        SDL_FRect area = {SDL_roundf(pen) + glyph->left, line + glyph->top, glyph->width, glyph->height};
        SDL_FRect from = {(float)glyph->x / ATLAS, (float)glyph->y / ATLAS, (float)glyph->width / ATLAS, (float)glyph->height / ATLAS};
        if (glyph->width)
            quad(&atlas, area, from, color, none, KIND_TEXT, 0.0f);
        pen += advance(font, (float)pixels, letter, text < end && *text ? (int)SDL_StepUTF8(&peek, NULL) : 0);
    }
}

float draw_text(font_t font, float size, float x, float baseline, align_t align, SDL_FColor color, const char *text)
{
    float width = draw_text_width(font, size, text);
    if (align == ALIGN_CENTER)
        x -= width / 2;
    else if (align == ALIGN_RIGHT)
        x -= width;
    write_line(font, size, x, baseline, color, text, strlen(text));
    return width;
}

void draw_label(font_t font, float size, SDL_FRect area, align_t align, SDL_FColor color, const char *text)
{
    float x = align == ALIGN_CENTER ? area.x + area.w / 2 : align == ALIGN_RIGHT ? area.x + area.w : area.x;
    float width = draw_text_width(font, size, text);
    if (width > area.w && area.w > 0.0f)
        size *= area.w / width;
    draw_text(font, size, x, area.y + area.h / 2 + size * CAPITAL * 0.86f, align, color, text);
}

float draw_paragraph(font_t font, float size, float x, float baseline, float width, SDL_FColor color, const char *text)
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
        baseline += size * LINE;
        text += fits;
        if (*text == ' ' || *text == '\n')
            text++;
    }
    return baseline - top;
}
