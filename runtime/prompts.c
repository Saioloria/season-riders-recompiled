#define COBJMACROS
#include "prompts.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#include "caption.h"
#include "gamepad.h"
#include "log.h"
#include "options.h"
#include "prompt_files.h"
#include "settings.h"
#include "spacing.h"

#define SHOWN 32
#define CAPTIONS 16
#define LETTERS 0.5f
#define LINES 480
#define TEXTURES 256
#define SMALLEST 8
#define CLOSE 0.35f
#define SOLID 128
#define FAINT 0x70FFFFFF
#define FRAME_FILL 0x18FFFFFF
#define FRAME_SURFACE 16
#define CURVE 160
#define CURVE_HEIGHT 2.0f
#define CURVE_PLATE 0xA00A0D18
#define CURVE_GOAL 0x50FFFFFF

typedef enum { KIND_BUTTON, KIND_PICTURE, KIND_CAPTION, KIND_FRAME } kind_t;

typedef struct {
    kind_t kind;
    char input[24];
    float x, y, size, height;
    D3DCOLOR color;
    int caption;
} prompt_t;

typedef struct {
    char text[96];
    int width, height;
    bool plate;
} caption_t;

typedef struct {
    float x, y, z, w;
    D3DCOLOR color;
    float u, v;
} vertex_t;

static prompt_t shown[SHOWN];
static int count;
static IDirect3DDevice9 *owner;
static IDirect3DTexture9 *textures[TEXTURES];
static bool forgotten;
static caption_t wanted[CAPTIONS], drawn[CAPTIONS];
static IDirect3DTexture9 *captions[CAPTIONS], *plain;
static float frame_line;
static int caption_count;
static struct {
    char text[LINES], drawn[LINES];
    float left, top;
    int line, line_drawn;
    IDirect3DTexture9 *texture;
} lines;

static struct {
    float heights[CURVE], goal;
    Uint32 colors[CURVE];
    int count;
} curve;

static int find_picture(const char *input)
{
    char name[48];
    snprintf(name, sizeof name, "%s_%s", gamepad_family(), input);
    for (int i = 0; i < TEXTURES && prompt_files[i].name; i++)
        if (!strcmp(prompt_files[i].name, name) || !strcmp(prompt_files[i].name, input))
            return i;
    return -1;
}

static prompt_edges_t measure_edges(const char *name)
{
    SDL_Surface *surface = prompts_picture(name);
    if (!surface)
        return (prompt_edges_t){0.5f, 0.5f, 0.5f, 0.5f, 1.0f};
    int left = surface->w, right = 0, top = surface->h, bottom = 0;
    for (int y = 0; y < surface->h; y++)
        for (int x = 0; x < surface->w; x++) {
            if (((const Uint8 *)surface->pixels)[y * surface->pitch + x * 4 + 3] < SOLID)
                continue;
            left = SDL_min(left, x);
            right = SDL_max(right, x + 1);
            top = SDL_min(top, y);
            bottom = SDL_max(bottom, y + 1);
        }
    float wide = (float)surface->w, high = (float)surface->h;
    prompt_edges_t edges = {0.5f - (float)left / wide, (float)right / wide - 0.5f, 0.5f - (float)top / high, (float)bottom / high - 0.5f, (float)(bottom - top) / high};
    SDL_DestroySurface(surface);
    return edges;
}

prompt_edges_t prompts_edges(const char *input, float size)
{
    static prompt_edges_t known[TEXTURES];
    int number = find_picture(input);
    prompt_edges_t whole = {0.5f, 0.5f, 0.5f, 0.5f, 1.0f}, *edges = number < 0 ? &whole : &known[number];
    if (edges->tall <= 0.0f)
        *edges = measure_edges(prompt_files[number].name);
    return (prompt_edges_t){edges->left * size, edges->right * size, edges->top * size, edges->bottom * size, edges->tall * size};
}

void prompts_clear(void)
{
    curve.count = 0;
    count = caption_count = 0;
    lines.text[0] = 0;
}

static void add(const char *input, float x, float y, float size, D3DCOLOR color)
{
    if (count == SHOWN)
        return;
    prompt_t *prompt = &shown[count++];
    prompt->kind = KIND_BUTTON;
    SDL_strlcpy(prompt->input, input, sizeof prompt->input);
    prompt->x = x;
    prompt->y = y;
    prompt->size = prompt->height = size;
    prompt->color = color;
}

void prompts_add(const char *input, float x, float y, float size)
{
    add(input, x, y, size, 0xFFFFFFFF);
}

void prompts_add_from(const char *input, float left, float y, float size)
{
    prompts_add(input, left + prompts_edges(input, size).left, y, size);
}

void prompts_add_up_to(const char *input, float right, float y, float size)
{
    prompts_add(input, right - prompts_edges(input, size).right, y, size);
}

void prompts_add_behind(const char *input, float edge, float y, float size)
{
    prompts_add_from(input, edge + prompts_edges(input, size).tall * GAP_INSIDE, y, size);
}

void prompts_add_above(const char *input, float x, float edge, float size)
{
    prompt_edges_t edges = prompts_edges(input, size);
    prompts_add(input, x, edge - edges.tall * GAP_INSIDE - edges.bottom, size);
}

void prompts_add_below(const char *input, float x, float edge, float size)
{
    prompt_edges_t edges = prompts_edges(input, size);
    prompts_add(input, x, edge + edges.tall * GAP_INSIDE + edges.top, size);
}

void prompts_add_faint(const char *input, float x, float y, float size)
{
    add(input, x, y, size, FAINT);
}

void prompts_add_picture(const char *name, float x, float y, float size, float strength)
{
    if (count == SHOWN)
        return;
    add(name, x, y, size, ((D3DCOLOR)(strength * 255.0f + 0.5f) << 24) | 0xFFFFFF);
    shown[count - 1].kind = KIND_PICTURE;
}

void prompts_add_caption(const char *text, float x, float y, float width, float height, bool plate)
{
    if (count == SHOWN || caption_count == CAPTIONS)
        return;
    caption_t *caption = &wanted[caption_count];
    memset(caption, 0, sizeof *caption);
    SDL_strlcpy(caption->text, text, sizeof caption->text);
    caption->width = (int)width;
    caption->height = (int)height;
    caption->plate = plate;
    add("", x, y, (float)caption->width, 0xFFFFFFFF);
    shown[count - 1].kind = KIND_CAPTION;
    shown[count - 1].caption = caption_count++;
    shown[count - 1].height = (float)caption->height;
}

void prompts_add_frame(float x, float y, float width, float height, float line)
{
    if (count == SHOWN)
        return;
    add("", x, y, width, 0xFFFFFFFF);
    shown[count - 1].kind = KIND_FRAME;
    shown[count - 1].height = height;
    frame_line = SDL_max(SDL_roundf(line), 1.0f);
}

void prompts_add_lines(const char *text, float left, float top, float line)
{
    SDL_strlcpy(lines.text, text, sizeof lines.text);
    lines.left = left;
    lines.top = top;
    lines.line = (int)line;
}

void prompts_add_curve(const float *heights, const Uint32 *colors, int number, float goal)
{
    curve.count = SDL_min(number, CURVE);
    curve.goal = goal;
    memcpy(curve.heights, heights, sizeof *heights * (size_t)curve.count);
    memcpy(curve.colors, colors, sizeof *colors * (size_t)curve.count);
}

static SDL_Surface *half(SDL_Surface *source)
{
    SDL_Surface *target = SDL_CreateSurface(source->w / 2, source->h / 2, SDL_PIXELFORMAT_ARGB8888);
    for (int y = 0; target && y < target->h; y++)
        for (int x = 0; x < target->w; x++) {
            unsigned sum[4] = {0}, alpha = 0;
            for (int i = 0; i < 4; i++) {
                const Uint8 *pixel = (Uint8 *)source->pixels + (y * 2 + i / 2) * source->pitch + (x * 2 + i % 2) * 4;
                for (int c = 0; c < 3; c++)
                    sum[c] += pixel[c] * pixel[3];
                alpha += pixel[3];
            }
            Uint8 *pixel = (Uint8 *)target->pixels + y * target->pitch + x * 4;
            for (int c = 0; c < 3; c++)
                pixel[c] = (Uint8)(alpha ? sum[c] / alpha : 0);
            pixel[3] = (Uint8)(alpha / 4);
        }
    return target;
}

static void fill(IDirect3DTexture9 *texture, UINT level, const SDL_Surface *surface)
{
    D3DLOCKED_RECT locked;
    if (FAILED(IDirect3DTexture9_LockRect(texture, level, &locked, NULL, 0)))
        return;
    for (int y = 0; y < surface->h; y++)
        memcpy((BYTE *)locked.pBits + y * locked.Pitch, (BYTE *)surface->pixels + y * surface->pitch,
               (size_t)surface->w * 4);
    IDirect3DTexture9_UnlockRect(texture, level);
}

IDirect3DTexture9 *prompts_upload(IDirect3DDevice9 *device, SDL_Surface *surface)
{
    IDirect3DTexture9 *texture = NULL;
    UINT levels = 1;
    if (!surface)
        return NULL;
    for (int size = SDL_min(surface->w, surface->h); size > SMALLEST; size /= 2)
        levels++;
    IDirect3DDevice9_CreateTexture(device, (UINT)surface->w, (UINT)surface->h, levels, 0, D3DFMT_A8R8G8B8,
                                   D3DPOOL_MANAGED, &texture, NULL);
    for (UINT level = 0; texture && surface && level < levels; level++) {
        fill(texture, level, surface);
        SDL_Surface *smaller = half(surface);
        SDL_DestroySurface(surface);
        surface = smaller;
    }
    SDL_DestroySurface(surface);
    return texture;
}

IDirect3DTexture9 *prompts_texture(IDirect3DDevice9 *device, const char *name)
{
    for (int i = 0; i < TEXTURES && prompt_files[i].name; i++) {
        if (strcmp(prompt_files[i].name, name))
            continue;
        if (!textures[i])
            textures[i] = prompts_upload(device, prompts_picture(name));
        return textures[i];
    }
    return NULL;
}

static IDirect3DTexture9 *find(IDirect3DDevice9 *device, const prompt_t *prompt)
{
    char name[48];
    if (prompt->kind == KIND_PICTURE)
        SDL_strlcpy(name, prompt->input, sizeof name);
    else
        snprintf(name, sizeof name, "%s_%s", gamepad_family(), prompt->input);
    return prompts_texture(device, name);
}

IDirect3DDevice9 *prompts_device(void)
{
    return owner;
}

void prompts_forget(void)
{
    forgotten = true;
}

static IDirect3DTexture9 *find_caption(IDirect3DDevice9 *device, int number)
{
    if (captions[number] && !memcmp(&wanted[number], &drawn[number], sizeof wanted[number]))
        return captions[number];
    if (captions[number])
        IDirect3DTexture9_Release(captions[number]);
    drawn[number] = wanted[number];
    captions[number] = prompts_upload(device, caption_draw(drawn[number].text, drawn[number].width, drawn[number].height, drawn[number].plate));
    return captions[number];
}

static void forget_textures(void)
{
    for (int i = 0; i < TEXTURES; i++)
        if (textures[i])
            IDirect3DTexture9_Release(textures[i]);
    memset(textures, 0, sizeof textures);
    forgotten = false;
}

void prompts_set_states(IDirect3DDevice9 *device)
{
    static const DWORD states[][2] = {
        {D3DRS_ZENABLE, FALSE}, {D3DRS_ZWRITEENABLE, FALSE}, {D3DRS_ALPHATESTENABLE, FALSE},
        {D3DRS_ALPHABLENDENABLE, TRUE}, {D3DRS_BLENDOP, D3DBLENDOP_ADD}, {D3DRS_SRCBLEND, D3DBLEND_SRCALPHA},
        {D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA}, {D3DRS_SEPARATEALPHABLENDENABLE, FALSE},
        {D3DRS_CULLMODE, D3DCULL_NONE}, {D3DRS_FILLMODE, D3DFILL_SOLID}, {D3DRS_LIGHTING, FALSE},
        {D3DRS_FOGENABLE, FALSE}, {D3DRS_STENCILENABLE, FALSE}, {D3DRS_SCISSORTESTENABLE, FALSE},
        {D3DRS_SRGBWRITEENABLE, FALSE}, {D3DRS_COLORWRITEENABLE, 0xF}, {D3DRS_WRAP0, 0},
    };
    static const DWORD stages[][2] = {
        {D3DTSS_COLOROP, D3DTOP_MODULATE}, {D3DTSS_COLORARG1, D3DTA_TEXTURE}, {D3DTSS_COLORARG2, D3DTA_DIFFUSE},
        {D3DTSS_ALPHAOP, D3DTOP_MODULATE}, {D3DTSS_ALPHAARG1, D3DTA_TEXTURE}, {D3DTSS_ALPHAARG2, D3DTA_DIFFUSE},
        {D3DTSS_TEXCOORDINDEX, 0}, {D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE},
    };
    static const DWORD samplers[][2] = {
        {D3DSAMP_MINFILTER, D3DTEXF_LINEAR}, {D3DSAMP_MAGFILTER, D3DTEXF_LINEAR}, {D3DSAMP_MIPFILTER, D3DTEXF_LINEAR},
        {D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP}, {D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP}, {D3DSAMP_SRGBTEXTURE, FALSE},
        {D3DSAMP_MIPMAPLODBIAS, 0}, {D3DSAMP_MAXMIPLEVEL, 0},
    };
    for (size_t i = 0; i < SDL_arraysize(states); i++)
        IDirect3DDevice9_SetRenderState(device, (D3DRENDERSTATETYPE)states[i][0], states[i][1]);
    for (size_t i = 0; i < SDL_arraysize(stages); i++)
        IDirect3DDevice9_SetTextureStageState(device, 0, (D3DTEXTURESTAGESTATETYPE)stages[i][0], stages[i][1]);
    for (size_t i = 0; i < SDL_arraysize(samplers); i++)
        IDirect3DDevice9_SetSamplerState(device, 0, (D3DSAMPLERSTATETYPE)samplers[i][0], samplers[i][1]);
    IDirect3DDevice9_SetTextureStageState(device, 1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    IDirect3DDevice9_SetTextureStageState(device, 1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    IDirect3DDevice9_SetVertexShader(device, NULL);
    IDirect3DDevice9_SetPixelShader(device, NULL);
    IDirect3DDevice9_SetFVF(device, D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1);
}

static void draw_corners(IDirect3DDevice9 *device, IDirect3DTexture9 *texture, float left, float top, float width, float height, D3DCOLOR color)
{
    vertex_t corners[4];
    for (int i = 0; i < 4; i++) {
        float u = (float)(i % 2), v = (float)(i / 2);
        corners[i] = (vertex_t){left + u * width, top + v * height, 0, 1, color, u, v};
    }
    IDirect3DDevice9_SetTexture(device, 0, (IDirect3DBaseTexture9 *)texture);
    IDirect3DDevice9_DrawPrimitiveUP(device, D3DPT_TRIANGLESTRIP, 2, corners, sizeof corners[0]);
}

static bool has_plain(IDirect3DDevice9 *device)
{
    if (plain)
        return true;
    SDL_Surface *surface = SDL_CreateSurface(FRAME_SURFACE, FRAME_SURFACE, SDL_PIXELFORMAT_ARGB8888);
    if (surface)
        SDL_FillSurfaceRect(surface, NULL, 0xFFFFFFFF);
    plain = prompts_upload(device, surface);
    return plain != NULL;
}

static void draw_curve(IDirect3DDevice9 *device, float left, float top, float width, float height)
{
    static vertex_t corners[CURVE * 6];
    static const float across[] = {0, 1, 0, 1, 1, 0}, down[] = {0, 0, 1, 0, 1, 1};
    float border = SDL_roundf(height * 0.1f), step = (width - border * 2.0f) / (float)curve.count;
    int used = 0;
    left = SDL_roundf(left) - 0.5f;
    top = SDL_roundf(top) - 0.5f;
    if (!has_plain(device))
        return;
    draw_corners(device, plain, left, top, width, height, CURVE_PLATE);
    draw_corners(device, plain, left + border, SDL_roundf(top + height - border - curve.goal * (height - border * 2.0f)) - 0.5f, width - border * 2.0f, 1.0f, CURVE_GOAL);
    for (int i = 0; i < curve.count; i++) {
        float tall = SDL_roundf(curve.heights[i] * (height - border * 2.0f));
        for (int k = 0; tall >= 1.0f && k < 6; k++)
            corners[used++] = (vertex_t){left + border + (float)i * step + across[k] * SDL_max(step, 1.0f), top + height - border - tall * (1.0f - down[k]), 0, 1, curve.colors[i], across[k], down[k]};
    }
    if (used)
        IDirect3DDevice9_DrawPrimitiveUP(device, D3DPT_TRIANGLELIST, (UINT)used / 3, corners, sizeof corners[0]);
}

static void draw_frame(IDirect3DDevice9 *device, const prompt_t *prompt)
{
    float left = SDL_roundf(prompt->x - prompt->size / 2) - 0.5f, top = SDL_roundf(prompt->y - prompt->height / 2) - 0.5f;
    float width = SDL_roundf(prompt->size), height = SDL_roundf(prompt->height), line = frame_line;
    if (!has_plain(device))
        return;
    draw_corners(device, plain, left, top, width, height, FRAME_FILL);
    draw_corners(device, plain, left, top, width, line, prompt->color);
    draw_corners(device, plain, left, top + height - line, width, line, prompt->color);
    draw_corners(device, plain, left, top + line, line, height - line * 2.0f, prompt->color);
    draw_corners(device, plain, left + width - line, top + line, line, height - line * 2.0f, prompt->color);
}

static void draw(IDirect3DDevice9 *device, const prompt_t *prompt)
{
    if (prompt->kind == KIND_FRAME) {
        draw_frame(device, prompt);
        return;
    }
    IDirect3DTexture9 *texture = prompt->kind == KIND_CAPTION ? find_caption(device, prompt->caption) : find(device, prompt);
    if (texture)
        draw_corners(device, texture, SDL_roundf(prompt->x - prompt->size / 2) - 0.5f, SDL_roundf(prompt->y - prompt->height / 2) - 0.5f, prompt->size, prompt->height,
                     prompt->color);
}

static void draw_lines(IDirect3DDevice9 *device)
{
    D3DSURFACE_DESC size;
    if (!lines.texture || lines.line != lines.line_drawn || strcmp(lines.text, lines.drawn)) {
        if (lines.texture)
            IDirect3DTexture9_Release(lines.texture);
        SDL_strlcpy(lines.drawn, lines.text, sizeof lines.drawn);
        lines.line_drawn = lines.line;
        lines.texture = prompts_upload(device, caption_draw_lines(lines.text, lines.line));
    }
    if (!lines.texture || FAILED(IDirect3DTexture9_GetLevelDesc(lines.texture, 0, &size)))
        return;
    draw_corners(device, lines.texture, SDL_roundf(lines.left) - 0.5f, SDL_roundf(lines.top) - 0.5f, (float)size.Width, (float)size.Height, 0xFFFFFFFF);
    if (curve.count)
        draw_curve(device, lines.left, SDL_roundf(lines.top) + (float)size.Height, (float)size.Width, SDL_roundf((float)lines.line * CURVE_HEIGHT));
}

static prompt_edges_t edges_of(const prompt_t *prompt)
{
    if (prompt->kind == KIND_BUTTON || prompt->kind == KIND_PICTURE)
        return prompts_edges(prompt->input, prompt->size);
    float tall = prompt->height * (prompt->kind == KIND_CAPTION && !wanted[prompt->caption].plate ? LETTERS : 1.0f);
    return (prompt_edges_t){prompt->size / 2.0f, prompt->size / 2.0f, tall / 2.0f, tall / 2.0f, tall};
}

static float gap_across(const prompt_t *a, const prompt_t *b)
{
    prompt_edges_t first = edges_of(a), second = edges_of(b);
    return SDL_max(b->x - second.left - a->x - first.right, a->x - first.left - b->x - second.right);
}

static float gap_down(const prompt_t *a, const prompt_t *b)
{
    prompt_edges_t first = edges_of(a), second = edges_of(b);
    return SDL_max(b->y - second.top - a->y - first.bottom, a->y - first.top - b->y - second.bottom);
}

static bool overlap(const prompt_t *a, const prompt_t *b)
{
    return a->kind == KIND_BUTTON && b->kind != KIND_PICTURE && b->kind != KIND_FRAME && gap_across(a, b) < -1.0f && gap_down(a, b) < -1.0f;
}

static bool too_close(const prompt_t *a, const prompt_t *b)
{
    float across = gap_across(a, b), down = gap_down(a, b), least = SDL_min(edges_of(a).tall, edges_of(b).tall) * CLOSE;
    return a->kind == KIND_BUTTON && b->kind != KIND_FRAME && !overlap(a, b) && across < least && down < least;
}

static void complain(const prompt_t *prompt, const char *problem, const char *other)
{
    static char last[96];
    char text[96];
    snprintf(text, sizeof text, "%s %s %s", prompt->input[0] ? prompt->input : "text", problem, other);
    if (!strcmp(text, last))
        return;
    SDL_strlcpy(last, text, sizeof last);
    log_line("prompts: %s, at %.0f %.0f, %.0f wide", text, prompt->x, prompt->y, prompt->size);
}

static void check_places(IDirect3DDevice9 *device)
{
    D3DVIEWPORT9 view;
    IDirect3DDevice9_GetViewport(device, &view);
    for (int i = 0; i < count; i++) {
        const prompt_t *prompt = &shown[i];
        if (prompt->x < prompt->size / 2 || prompt->y < prompt->height / 2 ||
            prompt->x > (float)view.Width - prompt->size / 2 || prompt->y > (float)view.Height - prompt->height / 2)
            complain(prompt, "leaves the picture", "");
        for (int k = i + 1; k < count; k++)
            if (overlap(prompt, &shown[k]) || overlap(&shown[k], prompt))
                complain(prompt, "lies on", shown[k].input[0] ? shown[k].input : "text");
            else if (too_close(prompt, &shown[k]) || too_close(&shown[k], prompt))
                complain(prompt, "stands too close to", shown[k].input[0] ? shown[k].input : "text");
    }
}

void prompts_report(void)
{
    for (int i = 0; i < count; i++)
        log_line("prompts: %s at %.0f %.0f, %.0f x %.0f", shown[i].input[0] ? shown[i].input : "text", shown[i].x,
                 shown[i].y, shown[i].size, shown[i].height);
}

void prompts_use(IDirect3DDevice9 *device)
{
    if (owner != device) {
        memset(textures, 0, sizeof textures);
        memset(captions, 0, sizeof captions);
        lines.texture = plain = NULL;
    }
    owner = device;
    if (forgotten)
        forget_textures();
}

void prompts_draw(IDirect3DDevice9 *device)
{
    IDirect3DStateBlock9 *before;
    prompts_use(device);
    if ((!count && !lines.text[0]) || FAILED(IDirect3DDevice9_CreateStateBlock(device, D3DSBT_ALL, &before)))
        return;
    if (SUCCEEDED(IDirect3DDevice9_BeginScene(device))) {
        prompts_set_states(device);
        if (options.seconds)
            check_places(device);
        for (int i = 0; i < count; i++)
            draw(device, &shown[i]);
        if (lines.text[0])
            draw_lines(device);
        IDirect3DDevice9_EndScene(device);
    }
    IDirect3DStateBlock9_Apply(before);
    IDirect3DStateBlock9_Release(before);
}
