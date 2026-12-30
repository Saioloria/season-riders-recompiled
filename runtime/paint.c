#define COBJMACROS
#include "paint.h"

#include <math.h>
#include <string.h>

#include "caption.h"
#include "display.h"
#include "options.h"
#include "prompts.h"

#define TEXTS 4
#define FEATHER 0.6f

typedef struct {
    float x, y, z, w;
    D3DCOLOR color;
    float u, v;
} vertex_t;

typedef struct {
    char text[128];
    int width, height;
    bool plate;
    unsigned used;
    IDirect3DTexture9 *texture;
} text_t;

static IDirect3DDevice9 *device, *owner;
static IDirect3DStateBlock9 *before;
static text_t texts[TEXTS];
static IDirect3DTexture9 *white;
static unsigned frame;
static float share_x, share_y;

bool paint_begin(void)
{
    IDirect3DSurface9 *target;
    D3DSURFACE_DESC size;
    RECT area;
    device = prompts_device();
    if (!device || FAILED(IDirect3DDevice9_GetRenderTarget(device, 0, &target)))
        return false;
    HRESULT known = IDirect3DSurface9_GetDesc(target, &size);
    IDirect3DSurface9_Release(target);
    display_area(&area);
    if (FAILED(known) || area.right <= 0 || area.bottom <= 0 || FAILED(IDirect3DDevice9_CreateStateBlock(device, D3DSBT_ALL, &before)))
        return false;
    if (owner != device) {
        SDL_Surface *surface = SDL_CreateSurface(4, 4, SDL_PIXELFORMAT_ARGB8888);
        memset(texts, 0, sizeof texts);
        SDL_FillSurfaceRect(surface, NULL, 0xFFFFFFFF);
        white = prompts_upload(device, surface);
    }
    owner = device;
    frame++;
    share_x = (float)size.Width / (float)area.right;
    share_y = (float)size.Height / (float)area.bottom;
    const D3DVIEWPORT9 view = {0, 0, size.Width, size.Height, 0.0f, 1.0f};
    IDirect3DDevice9_SetViewport(device, &view);
    prompts_set_states(device);
    return true;
}

void paint_end(void)
{
    IDirect3DStateBlock9_Apply(before);
    IDirect3DStateBlock9_Release(before);
    before = NULL;
}

static vertex_t corner(float x, float y, D3DCOLOR color, float u, float v)
{
    return (vertex_t){x * share_x - 0.5f, y * share_y - 0.5f, 0.0f, 1.0f, color, u, v};
}

static corner_t moved(const corner_t *corners, int count, int number, float distance)
{
    const corner_t *last = &corners[(number + count - 1) % count], *here = &corners[number], *next = &corners[(number + 1) % count];
    float ax = here->x - last->x, ay = here->y - last->y, bx = next->x - here->x, by = next->y - here->y;
    float a = max(hypotf(ax, ay), 0.001f), b = max(hypotf(bx, by), 0.001f);
    float x = ay / a + by / b, y = -ax / a - bx / b, along = max(1.0f + (ax * bx + ay * by) / (a * b), 0.2f);
    return (corner_t){here->x + x / along * distance, here->y + y / along * distance};
}

void paint_shape(const corner_t *corners, int count, D3DCOLOR color)
{
    vertex_t inner[PAINT_CORNERS], edge[2 * PAINT_CORNERS + 2];
    if (count > PAINT_CORNERS)
        return;
    for (int i = 0; i <= count; i++) {
        corner_t in = moved(corners, count, i % count, -FEATHER), out = moved(corners, count, i % count, FEATHER);
        if (i < count)
            inner[i <= count / 2 ? max(2 * i - 1, 0) : 2 * (count - i)] = corner(in.x, in.y, color, 0.0f, 0.0f);
        edge[2 * i] = corner(in.x, in.y, color, 0.0f, 0.0f);
        edge[2 * i + 1] = corner(out.x, out.y, color & 0xFFFFFF, 0.0f, 0.0f);
    }
    IDirect3DDevice9_SetTexture(device, 0, (IDirect3DBaseTexture9 *)white);
    IDirect3DDevice9_DrawPrimitiveUP(device, D3DPT_TRIANGLESTRIP, (UINT)count - 2, inner, sizeof inner[0]);
    IDirect3DDevice9_DrawPrimitiveUP(device, D3DPT_TRIANGLESTRIP, 2 * (UINT)count, edge, sizeof edge[0]);
}

static void rectangle(IDirect3DTexture9 *texture, float left, float top, float width, float height, D3DCOLOR color)
{
    vertex_t corners[4];
    if (!texture)
        return;
    for (int i = 0; i < 4; i++) {
        float u = (float)(i % 2), v = (float)(i / 2);
        corners[i] = corner(left + u * width, top + v * height, color, u, v);
    }
    IDirect3DDevice9_SetTexture(device, 0, (IDirect3DBaseTexture9 *)texture);
    IDirect3DDevice9_DrawPrimitiveUP(device, D3DPT_TRIANGLESTRIP, 2, corners, sizeof corners[0]);
}

void paint_picture(const char *name, float x, float y, float size, D3DCOLOR color)
{
    rectangle(prompts_texture(device, name), x - size / 2.0f, y - size / 2.0f, size, size, color);
}

static void write_text(const char *text, float x, float y, float width, float height, bool plate, D3DCOLOR color)
{
    text_t *oldest = &texts[0];
    int wide = (int)(width + 0.5f), high = (int)(height + 0.5f);
    for (int i = 0; i < TEXTS; i++) {
        text_t *entry = &texts[i];
        if (entry->texture && entry->width == wide && entry->height == high && entry->plate == plate && !strcmp(entry->text, text)) {
            oldest = entry;
            break;
        }
        if (entry->used < oldest->used)
            oldest = entry;
    }
    if (!oldest->texture || oldest->width != wide || oldest->height != high || oldest->plate != plate || strcmp(oldest->text, text)) {
        if (oldest->texture)
            IDirect3DTexture9_Release(oldest->texture);
        strncpy_s(oldest->text, sizeof oldest->text, text, _TRUNCATE);
        oldest->width = wide;
        oldest->height = high;
        oldest->plate = plate;
        oldest->texture = prompts_upload(device, caption_draw(oldest->text, wide, high, plate));
    }
    oldest->used = frame;
    rectangle(oldest->texture, floorf(x + 0.5f), floorf(y + 0.5f), (float)wide, (float)high, color);
}

void paint_text(const char *text, float x, float y, float width, float height, bool plate)
{
    write_text(text, x, y, width, height, plate, 0xFFFFFFFF);
}

void paint_text_in(const char *text, float x, float y, float width, float height, D3DCOLOR color)
{
    write_text(text, x, y, width, height, false, color);
}

D3DCOLOR paint_season(void)
{
    static const struct {
        const char *name;
        D3DCOLOR color;
    } seasons[] = {{"autumn", 0xFF3FBF8A}, {"winter", 0xFF9A5CF5}, {"spring", 0xFFFF86BD}, {"summer", 0xFFFF5A26}};
    for (size_t i = 0; i < ARRAYSIZE(seasons); i++)
        if (strstr(options.game, seasons[i].name))
            return seasons[i].color;
    return 0xFFFFFFFF;
}
