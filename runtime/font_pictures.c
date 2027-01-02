#define COBJMACROS
#include "font_pictures.h"

#include <SDL3/SDL.h>
#include <d3d9.h>
#include <math.h>

#include "controls.h"
#include "engine_info.h"
#include "gamepad.h"
#include "guest.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "pad_state.h"
#include "prompts.h"
#include "settings.h"

#define FONT_HEIGHT 0x88
#define FONT_LAST 0x98
#define FONT_MAP 0x9C
#define FONT_COUNT 0xA0
#define FONT_GLYPHS 0xA4
#define FONT_MATERIAL 0xBC
#define MATERIAL_TEXTURES 0x90

#define SYMBOLS 12
#define FIRST_SYMBOL 0x531
#define FIRST_SPARE 0x384
#define LAST_SPARE 0x3CE
#define LARGEST_FONT 30.0f
#define CELL_WIDTH 128
#define CELL_HEIGHT 72
#define DESIGN_HEIGHT 768.0f
#define SMALLEST_SIZE 8
#define LARGEST_SIZE 64
#define USUAL_SIZE 18
#define FULL_HEIGHT 44
#define SAMPLES 6
#define DXT3 MAKEFOURCC('D', 'X', 'T', '3')

typedef struct {
    float left, top, right, bottom;
    short offset, width, advance, state;
} glyph_t;

typedef struct {
    uint32_t version;
    int size;
} painted_t;

typedef struct {
    SDL_Surface *picture;
    int left, top, width, height;
} symbol_t;

static const GUID painted_id = {0x6b1f5a0e, 0x3f0c, 0x4f59, {0x9d, 0x55, 0x1c, 0x5e, 0x0a, 0x7d, 0x2b, 0x91}};
static const char *const functions[SYMBOLS] = {"forward", "back", "left", "right", "jump", "brake", "map", "click", "camera", "faster", "slower", "get_off"};
static const char *const directions[] = {"up", "down", "left", "right"};
static symbol_t symbols[SYMBOLS];
static char pictures[SYMBOLS][48];
static uint32_t version;
static int last_size = USUAL_SIZE;
static uint32_t menu_font;
static float menu_scale;

const char *font_pictures_symbol(const char *function)
{
    static char text[3];
    for (int i = 0; i < SYMBOLS; i++) {
        if (strcmp(functions[i], function))
            continue;
        text[0] = (char)(0xC0 | (FIRST_SYMBOL + i) >> 6);
        text[1] = (char)(0x80 | ((FIRST_SYMBOL + i) & 0x3F));
        return text;
    }
    return "";
}

static void name_picture(int symbol, char *name, size_t size)
{
    const char *function = functions[symbol], *family = gamepad_family();
    bool walks = symbol < (int)SDL_arraysize(directions), camera = !strcmp(function, "camera"), gets_off = !strcmp(function, "get_off");
    if (!pad_state.in_use && camera)
        SDL_strlcpy(name, "mouse_right", size);
    else if (!pad_state.in_use && (gets_off || !strcmp(function, "click")))
        SDL_strlcpy(name, "mouse_left", size);
    else if (!pad_state.in_use)
        SDL_snprintf(name, size, "key_%s", controls_key_picture(!strcmp(function, "faster") ? "forward" : !strcmp(function, "slower") ? "back" : function));
    else if (walks)
        SDL_snprintf(name, size, "%s_%s_stick_%s", family, settings.swap_sticks ? "right" : "left", directions[symbol]);
    else if (camera)
        SDL_snprintf(name, size, "%s_%s_stick", family, settings.swap_sticks ? "left" : "right");
    else
        SDL_snprintf(name, size, "%s_%s", family, controls_button_name(gets_off ? "cancel" : function));
}

static symbol_t measure(SDL_Surface *picture)
{
    int left = picture->w, right = -1, top = picture->h, bottom = -1;
    for (int y = 0; y < picture->h; y++)
        for (int x = 0; x < picture->w; x++) {
            if (((Uint8 *)picture->pixels + y * picture->pitch)[x * 4 + 3] < 128)
                continue;
            left = SDL_min(left, x);
            right = SDL_max(right, x);
            top = SDL_min(top, y);
            bottom = SDL_max(bottom, y);
        }
    int height = SDL_max(bottom - top + 1, FULL_HEIGHT);
    return (symbol_t){picture, left, (top + bottom + 1 - height) / 2, right - left + 1, height};
}

void font_pictures_update(void)
{
    bool changed = !version;
    if (options.original)
        return;
    for (int i = 0; i < SYMBOLS; i++) {
        char name[sizeof pictures[0]];
        name_picture(i, name, sizeof name);
        if (!strcmp(name, pictures[i]))
            continue;
        SDL_Surface *picture = prompts_picture(name);
        SDL_strlcpy(pictures[i], name, sizeof pictures[i]);
        SDL_DestroySurface(symbols[i].picture);
        symbols[i] = picture ? measure(picture) : (symbol_t){0};
        changed = true;
    }
    version += changed;
}

static short width_of(int symbol, float height)
{
    const symbol_t *source = &symbols[symbol];
    return (short)(source->picture ? lroundf((height - 2.0f) * (float)source->width / (float)source->height) : 1);
}

static void sample(const symbol_t *symbol, float left, float top, float width, float height, Uint8 *result)
{
    unsigned sum[4] = {0};
    for (int i = 0; i < SAMPLES * SAMPLES; i++) {
        int x = (int)(left + width * ((float)(i % SAMPLES) + 0.5f) / SAMPLES);
        int y = (int)floorf(top + height * ((float)(i / SAMPLES) + 0.5f) / SAMPLES);
        if (x < 0 || y < 0 || x >= symbol->picture->w || y >= symbol->picture->h)
            continue;
        const Uint8 *pixel = (Uint8 *)symbol->picture->pixels + y * symbol->picture->pitch + x * 4;
        for (int c = 0; c < 3; c++)
            sum[c] += pixel[c] * pixel[3];
        sum[3] += pixel[3];
    }
    for (int c = 0; c < 3; c++)
        result[c] = (Uint8)(sum[3] ? sum[c] / sum[3] : 255);
    result[3] = (Uint8)(sum[3] / (SAMPLES * SAMPLES));
}

static void paint_symbol(const symbol_t *symbol, Uint8 *target, int pitch, int width, int size)
{
    int margin = SDL_max(1, (int)lroundf((float)size / USUAL_SIZE)), height = size - 2 * margin;
    float step_x = (float)symbol->width / (float)width, step_y = (float)symbol->height / (float)height;
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++)
            sample(symbol, (float)symbol->left + (float)x * step_x, (float)symbol->top + (float)y * step_y, step_x, step_y,
                   target + (y + margin) * pitch + x * 4);
}

static int columns(UINT width)
{
    return (int)width / CELL_WIDTH;
}

static void paint(IDirect3DTexture9 *atlas, const D3DSURFACE_DESC *shape, float height, int size)
{
    const painted_t painted = {version, size};
    LONG top = (LONG)shape->Height / 2;
    RECT area = {0, top, (LONG)shape->Width, (LONG)shape->Height};
    D3DLOCKED_RECT locked;
    if (FAILED(IDirect3DTexture9_LockRect(atlas, 0, &locked, &area, 0)))
        return;
    for (LONG y = 0; y < top; y++)
        memset((Uint8 *)locked.pBits + y * locked.Pitch, 0, shape->Width * 4);
    for (int i = 0; i < SYMBOLS; i++) {
        int x = i % columns(shape->Width) * CELL_WIDTH, y = i / columns(shape->Width) * CELL_HEIGHT;
        int width = SDL_min((int)lroundf((float)width_of(i, height) * (float)size / height), CELL_WIDTH - 2);
        if (symbols[i].picture && y + size <= top && width > 0)
            paint_symbol(&symbols[i], (Uint8 *)locked.pBits + y * locked.Pitch + x * 4, locked.Pitch, width, size);
    }
    IDirect3DTexture9_UnlockRect(atlas, 0);
    IDirect3DTexture9_SetPrivateData(atlas, &painted_id, &painted, sizeof painted, 0);
}

static void unpack_block(const Uint8 *block, Uint8 *target, int pitch)
{
    Uint16 ends[2];
    Uint32 choices;
    Uint8 colors[4][3];
    memcpy(ends, block + 8, sizeof ends);
    memcpy(&choices, block + 12, sizeof choices);
    for (int i = 0; i < 2; i++) {
        colors[i][2] = (Uint8)((ends[i] >> 11) * 255 / 31);
        colors[i][1] = (Uint8)((ends[i] >> 5 & 63) * 255 / 63);
        colors[i][0] = (Uint8)((ends[i] & 31) * 255 / 31);
    }
    for (int c = 0; c < 3; c++) {
        colors[2][c] = (Uint8)((colors[0][c] * 2 + colors[1][c]) / 3);
        colors[3][c] = (Uint8)((colors[0][c] + colors[1][c] * 2) / 3);
    }
    for (int i = 0; i < 16; i++) {
        Uint8 *pixel = target + i / 4 * pitch + i % 4 * 4;
        memcpy(pixel, colors[choices >> i * 2 & 3], 3);
        pixel[3] = (Uint8)((block[i / 2] >> i % 2 * 4 & 15) * 17);
    }
}

static bool copy_font(IDirect3DTexture9 *from, IDirect3DTexture9 *to, const D3DSURFACE_DESC *shape)
{
    D3DLOCKED_RECT source, target;
    if (FAILED(IDirect3DTexture9_LockRect(from, 0, &source, NULL, D3DLOCK_READONLY)))
        return false;
    bool open = SUCCEEDED(IDirect3DTexture9_LockRect(to, 0, &target, NULL, 0));
    if (open) {
        memset(target.pBits, 0, (size_t)target.Pitch * shape->Height * 2);
        for (UINT y = 0; shape->Format == D3DFMT_A8R8G8B8 && y < shape->Height; y++)
            memcpy((Uint8 *)target.pBits + y * target.Pitch, (Uint8 *)source.pBits + y * source.Pitch, shape->Width * 4);
        for (UINT y = 0; shape->Format == DXT3 && y < shape->Height; y += 4)
            for (UINT x = 0; x < shape->Width; x += 4)
                unpack_block((Uint8 *)source.pBits + y / 4 * source.Pitch + x * 4,
                             (Uint8 *)target.pBits + y * target.Pitch + x * 4, target.Pitch);
        IDirect3DTexture9_UnlockRect(to, 0);
    }
    IDirect3DTexture9_UnlockRect(from, 0);
    return open;
}

static uint32_t image_of(uint32_t font)
{
    uint32_t material = MEM32(font + FONT_MATERIAL), textures = material ? MEM32(material + MATERIAL_TEXTURES) : 0;
    uint32_t texture = textures ? MEM32(textures) : 0;
    return texture ? texture + engine_info.texture_image : 0;
}

static bool is_atlas(IDirect3DTexture9 *texture)
{
    painted_t painted;
    DWORD size = sizeof painted;
    return SUCCEEDED(IDirect3DTexture9_GetPrivateData(texture, &painted_id, &painted, &size));
}

static bool make_atlas(uint32_t image)
{
    const painted_t nothing = {0, 0};
    IDirect3DTexture9 *old = (IDirect3DTexture9 *)guest_object_host(MEM32(image)), *atlas = NULL;
    IDirect3DDevice9 *device;
    D3DSURFACE_DESC shape;
    if (is_atlas(old))
        return true;
    if (FAILED(IDirect3DTexture9_GetLevelDesc(old, 0, &shape)) || columns(shape.Width) < 1 ||
        (shape.Format != D3DFMT_A8R8G8B8 && shape.Format != DXT3) || FAILED(IDirect3DTexture9_GetDevice(old, &device)))
        return false;
    IDirect3DDevice9_CreateTexture(device, shape.Width, shape.Height * 2, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &atlas,
                                   NULL);
    IDirect3DDevice9_Release(device);
    if (!atlas)
        return false;
    if (!copy_font(old, atlas, &shape)) {
        IDirect3DTexture9_Release(atlas);
        return false;
    }
    IDirect3DTexture9_SetPrivateData(atlas, &painted_id, &nothing, sizeof nothing, 0);
    MEM32(image) = guest_object(GUEST_TEXTURE, atlas);
    IDirect3DTexture9_Release(old);
    return true;
}

static uint16_t *map_of(uint32_t font)
{
    return (uint16_t *)guest_pointer(MEM32(font + FONT_MAP));
}

static bool has_room(uint32_t font)
{
    const uint16_t *map = map_of(font);
    int spare = 0;
    if (!map || !MEM32(font + FONT_GLYPHS) || MEM16(font + FONT_LAST) < FIRST_SYMBOL + SYMBOLS)
        return false;
    for (int c = FIRST_SPARE; c <= LAST_SPARE; c++)
        spare += map[c] != 0;
    return spare >= SYMBOLS;
}

static void take_glyphs(uint32_t font)
{
    glyph_t *glyphs = (glyph_t *)guest_pointer(MEM32(font + FONT_GLYPHS));
    uint16_t *map = map_of(font);
    int symbol = 0;
    for (uint32_t i = 0; i < MEM32(font + FONT_COUNT); i++) {
        glyphs[i].top /= 2.0f;
        glyphs[i].bottom /= 2.0f;
    }
    for (int c = FIRST_SPARE; c <= LAST_SPARE && symbol < SYMBOLS; c++) {
        if (!map[c])
            continue;
        glyphs[map[c]].state = 0;
        map[FIRST_SYMBOL + symbol++] = map[c];
        map[c] = 0;
    }
}

static void set_glyphs(uint32_t font, const D3DSURFACE_DESC *shape, int size)
{
    float height = *(float *)guest_pointer(font + FONT_HEIGHT);
    short state = (short)(((version << 6 | (uint32_t)size) & 0x7FFF) + 1);
    for (int i = 0; i < SYMBOLS; i++) {
        glyph_t *glyph = (glyph_t *)guest_pointer(MEM32(font + FONT_GLYPHS)) + map_of(font)[FIRST_SYMBOL + i];
        if (glyph->state == state)
            return;
        short width = width_of(i, height);
        float left = (float)(i % columns(shape->Width) * CELL_WIDTH);
        float top = (float)(shape->Height / 2 + i / columns(shape->Width) * CELL_HEIGHT);
        float pixels = (float)SDL_min((int)lroundf((float)width * (float)size / height), CELL_WIDTH - 2);
        *glyph = (glyph_t){left / (float)shape->Width, top / (float)shape->Height, (left + pixels) / (float)shape->Width,
                           (top + (float)size) / (float)shape->Height, 1, width, (short)(width + 1), state};
    }
}

static bool ready(uint32_t font, D3DSURFACE_DESC *shape)
{
    uint32_t image = version && !options.original ? image_of(font) : 0;
    if (!image || !MEM32(image) || *(float *)guest_pointer(font + FONT_HEIGHT) > LARGEST_FONT || !map_of(font))
        return false;
    if (!map_of(font)[FIRST_SYMBOL]) {
        if (!has_room(font) || !make_atlas(image))
            return false;
        take_glyphs(font);
    }
    return SUCCEEDED(IDirect3DTexture9_GetLevelDesc((IDirect3DTexture9 *)guest_object_host(MEM32(image)), 0, shape));
}

void font_pictures_prepare(uint32_t font)
{
    D3DSURFACE_DESC shape;
    if (ready(font, &shape))
        set_glyphs(font, &shape, last_size);
}

static bool has_symbol(uint32_t text)
{
    for (const uint16_t *letter = (const uint16_t *)guest_pointer(text); letter && *letter; letter++)
        if (*letter >= FIRST_SYMBOL && *letter < FIRST_SYMBOL + SYMBOLS)
            return true;
    return false;
}

static float text_width(uint32_t font, uint32_t text)
{
    const uint16_t *map = map_of(font);
    const glyph_t *glyphs = (const glyph_t *)guest_pointer(MEM32(font + FONT_GLYPHS));
    uint32_t last = MEM16(font + FONT_LAST);
    float line = 0.0f, width = 0.0f;
    for (const uint16_t *letter = (const uint16_t *)guest_pointer(text); map && letter && *letter; letter++) {
        if (*letter == '\n')
            line = 0.0f;
        else if (*letter <= last && map[*letter] < MEM32(font + FONT_COUNT))
            line += (float)glyphs[map[*letter]].advance;
        width = SDL_max(width, line);
    }
    return width;
}

float font_pictures_width(uint32_t text)
{
    return menu_font && text ? text_width(menu_font, text) * menu_scale : 0.0f;
}

void font_pictures_draw(uint32_t font, uint32_t text, float scale)
{
    D3DSURFACE_DESC shape;
    painted_t painted = {0};
    DWORD length = sizeof painted;
    if (*(float *)guest_pointer(font + FONT_HEIGHT) > LARGEST_FONT && MEM32(font + FONT_MAP) && MEM32(font + FONT_GLYPHS)) {
        menu_font = font;
        menu_scale = scale;
    }
    if (!ready(font, &shape))
        return;
    if (has_symbol(text)) {
        float height = *(float *)guest_pointer(font + FONT_HEIGHT);
        IDirect3DTexture9 *atlas = (IDirect3DTexture9 *)guest_object_host(MEM32(image_of(font)));
        float screen = engine_info.screen_size ? (float)MEM32(engine_info.screen_size + 4) / DESIGN_HEIGHT : 1.0f;
        last_size = SDL_clamp((int)lroundf(height * scale * screen), SMALLEST_SIZE, LARGEST_SIZE);
        IDirect3DTexture9_GetPrivateData(atlas, &painted_id, &painted, &length);
        if (painted.version != version || painted.size != last_size)
            paint(atlas, &shape, height, last_size);
    }
    set_glyphs(font, &shape, last_size);
}

static IDirect3DBaseTexture9 *bind(IDirect3DTexture9 *owner, IDirect3DBaseTexture9 *texture)
{
    IDirect3DDevice9 *device;
    IDirect3DBaseTexture9 *before = NULL;
    if (FAILED(IDirect3DTexture9_GetDevice(owner, &device)))
        return NULL;
    IDirect3DDevice9_GetTexture(device, 0, &before);
    IDirect3DDevice9_SetTexture(device, 0, texture);
    IDirect3DDevice9_Release(device);
    return before;
}

void font_pictures_draw_with(uint32_t font, void (*draw)(void))
{
    uint32_t image = image_of(font);
    IDirect3DTexture9 *own = image && MEM32(image) ? (IDirect3DTexture9 *)guest_object_host(MEM32(image)) : NULL;
    if (!own) {
        draw();
        return;
    }
    IDirect3DBaseTexture9 *before = bind(own, (IDirect3DBaseTexture9 *)own);
    draw();
    IDirect3DBaseTexture9 *last = bind(own, before);
    if (last)
        IDirect3DBaseTexture9_Release(last);
    if (before)
        IDirect3DBaseTexture9_Release(before);
}
