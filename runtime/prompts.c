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

#define SHOWN 32
#define CAPTIONS 4
#define LINES 480
#define TEXTURES 256
#define SMALLEST 8
#define FAINT 0x70FFFFFF
#define SOLID 128
#define DARK 24
#define UNUSED 110
#define LARGEST 128

typedef enum { KIND_BUTTON, KIND_PICTURE, KIND_CAPTION } kind_t;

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
static IDirect3DTexture9 *captions[CAPTIONS];
static int caption_count;
static struct {
    char text[LINES], drawn[LINES];
    float left, top;
    int line, line_drawn;
    IDirect3DTexture9 *texture;
} lines;

void prompts_clear(void)
{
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

void prompts_add_lines(const char *text, float left, float top, float line)
{
    SDL_strlcpy(lines.text, text, sizeof lines.text);
    lines.left = left;
    lines.top = top;
    lines.line = (int)line;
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

static Uint8 *pixel_at(const SDL_Surface *surface, int x, int y)
{
    return (Uint8 *)surface->pixels + y * surface->pitch + x * 4;
}

static void mark_outside(const SDL_Surface *surface, bool *outside)
{
    bool changed = true;
    int width = surface->w, height = surface->h;
    while (changed) {
        changed = false;
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++) {
                bool edge = !x || !y || x == width - 1 || y == height - 1;
                if (outside[y * width + x] || pixel_at(surface, x, y)[3] >= SOLID)
                    continue;
                if (!edge && !outside[y * width + x - 1] && !outside[y * width + x + 1] &&
                    !outside[(y - 1) * width + x] && !outside[(y + 1) * width + x])
                    continue;
                outside[y * width + x] = changed = true;
            }
    }
}

static void make_solid(SDL_Surface *surface, bool white, bool has_unused_parts)
{
    static bool outside[LARGEST * LARGEST];
    if (surface->w > LARGEST || surface->h > LARGEST)
        return;
    memset(outside, 0, sizeof outside);
    mark_outside(surface, outside);
    for (int y = 0; y < surface->h; y++)
        for (int x = 0; x < surface->w; x++) {
            Uint8 *pixel = pixel_at(surface, x, y);
            bool colored = SDL_max(pixel[0], SDL_max(pixel[1], pixel[2])) - SDL_min(pixel[0], SDL_min(pixel[1], pixel[2])) > DARK;
            for (int c = 0; c < 3 && white; c++)
                pixel[c] = has_unused_parts && !colored ? UNUSED : 255;
            if (outside[y * surface->w + x])
                continue;
            for (int c = 0; c < 3; c++)
                pixel[c] = (Uint8)(DARK + (pixel[c] - DARK) * pixel[3] / 255);
            pixel[3] = 255;
        }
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

static SDL_Surface *read_picture(const prompt_file_t *file)
{
    SDL_Surface *loaded = SDL_LoadPNG_IO(SDL_IOFromConstMem(file->data, file->size), true);
    SDL_Surface *surface = loaded ? SDL_ConvertSurface(loaded, SDL_PIXELFORMAT_ARGB8888) : NULL;
    SDL_DestroySurface(loaded);
    bool ours = !strncmp(file->name, "wheel_", 6) || !strncmp(file->name, "bar_", 4);
    if (surface && !ours)
        make_solid(surface, settings.white_buttons, strstr(file->name, "dpad") != NULL);
    else if (!surface)
        log_line("picture %s: %s", file->name, SDL_GetError());
    return surface;
}

SDL_Surface *prompts_picture(const char *name)
{
    for (int i = 0; prompt_files[i].name; i++)
        if (!strcmp(prompt_files[i].name, name))
            return read_picture(&prompt_files[i]);
    log_line("there is no picture %s", name);
    return NULL;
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
            textures[i] = prompts_upload(device, read_picture(&prompt_files[i]));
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

static void draw(IDirect3DDevice9 *device, const prompt_t *prompt)
{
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
}

static bool overlap(const prompt_t *a, const prompt_t *b)
{
    return a->kind == KIND_BUTTON && b->kind != KIND_PICTURE &&
           SDL_fabsf(a->x - b->x) < (a->size + b->size) / 2 - 1 &&
           SDL_fabsf(a->y - b->y) < (a->height + b->height) / 2 - 1;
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
    }
}

void prompts_report(void)
{
    for (int i = 0; i < count; i++)
        log_line("prompts: %s at %.0f %.0f, %.0f x %.0f", shown[i].input[0] ? shown[i].input : "text", shown[i].x,
                 shown[i].y, shown[i].size, shown[i].height);
}

void prompts_draw(IDirect3DDevice9 *device)
{
    IDirect3DStateBlock9 *before;
    if (owner != device) {
        memset(textures, 0, sizeof textures);
        memset(captions, 0, sizeof captions);
        lines.texture = NULL;
    }
    owner = device;
    if (forgotten)
        forget_textures();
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
