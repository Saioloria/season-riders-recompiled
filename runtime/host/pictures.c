#define COBJMACROS
#include <SDL3/SDL.h>
#include <d3d9.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "log.h"
#include "objects.h"
#include "render9_inner.h"
#include "shim.h"
#include "stb_image.h"

#define DDS_MAGIC 0x20534444u
#define DDS_HEADER 128
#define DDS_FOURCC 4
#define DDS_RGB 0x40
#define DDS_BRIGHTNESS 0x20000
#define DDS_BUMP 0x80000
#define SHADER_VERSION 0xFFFF0101u
#define SHADER_END 0x0000FFFFu
#define FROM_FILE 0xFFFFFFFDu
#define SAME_SIZE 0xFFFFFFFEu
#define USUAL 0xFFFFFFFFu
#define MOST_LEVELS 14

typedef struct {
    LONG references;
    uint32_t size;
    void *data;
} bytes_t;

typedef struct {
    uint32_t magic, size, flags, height, width, pitch, depth, levels, reserved[11], pixel_size, pixel_flags, fourcc, bits, red, green, blue, alpha, caps, more_caps[4];
} dds_t;

typedef struct {
    UINT width, height, levels;
    D3DFORMAT format;
    const uint8_t *data[MOST_LEVELS];
    uint8_t *owned;
} picture_file_t;

typedef struct {
    IDirect3DDevice9 *device;
    LONG references;
    UINT width, height;
    D3DFORMAT format, depth_format;
    BOOL has_depth;
    IDirect3DSurface9 *depth, *kept_target, *kept_depth;
    D3DVIEWPORT9 kept_view;
} target_t;

static uint32_t give_bytes(const void *data, uint32_t size)
{
    bytes_t *bytes = SDL_calloc(1, sizeof *bytes);
    *bytes = (bytes_t){1, size, guest_memory(size)};
    if (data)
        memcpy(bytes->data, data, size);
    return guest_object(GUEST_BYTES, bytes);
}

METHOD(bytes, QueryInterface, 3)
{
    RETURN(E_NOINTERFACE);
}

METHOD(bytes, AddRef, 1)
{
    RETURN(++((bytes_t *)SELF)->references);
}

METHOD(bytes, Release, 1)
{
    bytes_t *bytes = SELF;
    LONG left = --bytes->references;
    if (!left) {
        guest_object_gone(bytes);
        guest_memory_free(bytes->data);
        SDL_free(bytes);
    }
    RETURN(left);
}

METHOD(bytes, GetBufferPointer, 1)
{
    RETURN(guest_address(((bytes_t *)SELF)->data));
}

METHOD(bytes, GetBufferSize, 1)
{
    RETURN(((bytes_t *)SELF)->size);
}

FUNCTION(D3DXAssembleShader, 7)
{
    static const struct {
        uint32_t mark, kind;
    } known[] = {{0xA28901C9, 1}, {0x89BE06E3, 1}, {0xA8FE5986, 2}, {0xDD8B8560, 3}, {0xCF99990C, 4}};
    const uint8_t *text = APTR(0);
    uint32_t mark = 2166136261u, kind = 0;
    for (uint32_t i = 0; i < A32(1); i++)
        mark = (mark ^ text[i]) * 16777619u;
    for (size_t i = 0; i < SDL_arraysize(known); i++)
        if (known[i].mark == mark)
            kind = known[i].kind;
    if (!kind)
        hle_fatal("the text of a pixel shader is not known, %08X: %.*s", mark, (int)A32(1), (const char *)text);
    const uint32_t code[3] = {SHADER_VERSION, SHADER_OF_OURS | kind, SHADER_END};
    MEM32(A32(5)) = give_bytes(code, sizeof code);
    if (A32(6))
        MEM32(A32(6)) = 0;
    RETURN(D3D_OK);
}

static uint32_t no_effect(uint32_t effect, uint32_t errors)
{
    log_line("the game asks for an effect of D3DX, which is not there");
    MEM32(effect) = 0;
    if (errors)
        MEM32(errors) = 0;
    return (uint32_t)E_FAIL;
}

FUNCTION(D3DXCreateEffectFromFileA, 8)
{
    RETURN(no_effect(A32(6), A32(7)));
}

FUNCTION(D3DXCreateEffect, 9)
{
    RETURN(no_effect(A32(7), A32(8)));
}

static D3DFORMAT format_of_dds(const dds_t *header)
{
    static const struct {
        uint32_t flag, bits, red, alpha;
        D3DFORMAT format;
    } known[] = {{DDS_RGB, 32, 0xFF0000, 0xFF000000, D3DFMT_A8R8G8B8}, {DDS_RGB, 32, 0xFF0000, 0, D3DFMT_X8R8G8B8}, {DDS_RGB, 24, 0xFF0000, 0, D3DFMT_R8G8B8}, {DDS_RGB, 16, 0xF800, 0, D3DFMT_R5G6B5},
                 {DDS_RGB, 16, 0x7C00, 0x8000, D3DFMT_A1R5G5B5}, {DDS_RGB, 16, 0xF00, 0xF000, D3DFMT_A4R4G4B4}, {DDS_BUMP, 16, 0xFF, 0, D3DFMT_V8U8}, {DDS_BRIGHTNESS, 8, 0xFF, 0, D3DFMT_L8}};
    if (header->pixel_flags & DDS_FOURCC)
        return (D3DFORMAT)header->fourcc;
    for (size_t i = 0; i < SDL_arraysize(known); i++)
        if (header->pixel_flags & known[i].flag && header->bits == known[i].bits && header->red == known[i].red && (header->pixel_flags & 1 ? header->alpha : 0) == known[i].alpha)
            return known[i].format;
    return D3DFMT_UNKNOWN;
}

static UINT bytes_of(D3DFORMAT format)
{
    return format == D3DFMT_R8G8B8 ? 3 : format == D3DFMT_L8 ? 1 : 0;
}

static UINT pitch_of(D3DFORMAT format, UINT width)
{
    return bytes_of(format) ? width * bytes_of(format) : picture_pitch(format, width);
}

static UINT rows_of(D3DFORMAT format, UINT height)
{
    return bytes_of(format) ? height : picture_rows(format, height);
}

static bool is_known(D3DFORMAT format)
{
    return bytes_of(format) || picture_kind(format) != SDL_GPU_TEXTUREFORMAT_INVALID;
}

static bool read_dds(picture_file_t *file, const uint8_t *data, size_t size, UINT skipped)
{
    const dds_t *header = (const dds_t *)data;
    size_t at = DDS_HEADER;
    if (size < DDS_HEADER || header->magic != DDS_MAGIC)
        return false;
    file->format = format_of_dds(header);
    UINT levels = SDL_clamp(header->levels, 1, MOST_LEVELS);
    if (!is_known(file->format)) {
        log_line("a picture has a format that is not known: flags %X, %.4s, %u bits", header->pixel_flags, (const char *)&header->fourcc, header->bits);
        return false;
    }
    skipped = SDL_min(skipped, levels - 1);
    for (UINT i = 0; i < levels; i++) {
        UINT width = SDL_max(header->width >> i, 1), height = SDL_max(header->height >> i, 1);
        size_t length = (size_t)pitch_of(file->format, width) * rows_of(file->format, height);
        if (at + length > size)
            break;
        if (i == skipped) {
            file->width = width;
            file->height = height;
        }
        if (i >= skipped)
            file->data[file->levels++] = data + at;
        at += length;
    }
    return file->levels > 0;
}

static bool read_other(picture_file_t *file, const uint8_t *data, size_t size)
{
    int width, height, parts;
    file->owned = stbi_load_from_memory(data, (int)size, &width, &height, &parts, 4);
    if (!file->owned)
        return false;
    for (int i = 0; i < width * height; i++) {
        uint8_t red = file->owned[i * 4];
        file->owned[i * 4] = file->owned[i * 4 + 2];
        file->owned[i * 4 + 2] = red;
    }
    file->width = (UINT)width;
    file->height = (UINT)height;
    file->levels = 1;
    file->format = parts == 2 || parts == 4 ? D3DFMT_A8R8G8B8 : D3DFMT_X8R8G8B8;
    file->data[0] = file->owned;
    return true;
}

static void colors_of(const uint8_t *block, bool three, uint8_t colors[4][4])
{
    const UINT ends[2] = {block[0] | (UINT)block[1] << 8, block[2] | (UINT)block[3] << 8};
    for (int i = 0; i < 2; i++) {
        UINT red = ends[i] >> 11, green = ends[i] >> 5 & 63, blue = ends[i] & 31;
        const uint8_t color[4] = {(uint8_t)(blue << 3 | blue >> 2), (uint8_t)(green << 2 | green >> 4), (uint8_t)(red << 3 | red >> 2), 255};
        memcpy(colors[i], color, 4);
    }
    bool four = !three || ends[0] > ends[1];
    for (int c = 0; c < 4; c++) {
        colors[2][c] = (uint8_t)(four ? (2 * colors[0][c] + colors[1][c]) / 3 : (colors[0][c] + colors[1][c]) / 2);
        colors[3][c] = (uint8_t)(four ? (colors[0][c] + 2 * colors[1][c]) / 3 : 0);
    }
}

static void unpack_blocks(const uint8_t *from, D3DFORMAT format, UINT width, UINT height, uint8_t *to)
{
    bool first = format == D3DFMT_DXT1;
    for (UINT y = 0; y < height; y += 4)
        for (UINT x = 0; x < width; x += 4, from += first ? 8 : 16) {
            uint8_t colors[4][4], alphas[8] = {first ? 255 : from[0], first ? 255 : from[1]};
            const uint8_t *block = first ? from : from + 8;
            uint64_t chosen_alpha = 0;
            colors_of(block, first, colors);
            memcpy(&chosen_alpha, from, 8);
            for (int i = 0; format == D3DFMT_DXT5 && i < 6; i++)
                alphas[i + 2] = (uint8_t)(alphas[0] > alphas[1] ? ((6 - i) * alphas[0] + (i + 1) * alphas[1]) / 7 : i < 4 ? ((4 - i) * alphas[0] + (i + 1) * alphas[1]) / 5 : i == 5 ? 255 : 0);
            for (UINT i = 0; i < 16; i++) {
                UINT u = x + i % 4, v = y + i / 4;
                if (u >= width || v >= height)
                    continue;
                uint8_t *pixel = to + ((size_t)v * width + u) * 4;
                memcpy(pixel, colors[block[4 + i / 4] >> (i % 4 * 2) & 3], 4);
                if (format == D3DFMT_DXT3)
                    pixel[3] = (uint8_t)((chosen_alpha >> (i * 4) & 15) * 17);
                else if (format == D3DFMT_DXT5)
                    pixel[3] = alphas[chosen_alpha >> (16 + i * 3) & 7];
            }
        }
}

static uint8_t *unpack(const picture_file_t *file)
{
    size_t count = (size_t)file->width * file->height;
    const uint8_t *from = file->data[0];
    uint8_t *to = SDL_malloc(count * 4);
    if (!to)
        return NULL;
    if (file->format == D3DFMT_DXT1 || file->format == D3DFMT_DXT3 || file->format == D3DFMT_DXT5) {
        unpack_blocks(from, file->format, file->width, file->height, to);
        return to;
    }
    for (size_t i = 0; i < count; i++) {
        uint8_t *pixel = to + i * 4;
        UINT value = file->format == D3DFMT_R8G8B8 || file->format == D3DFMT_L8 ? 0 : from[i * 2] | (UINT)from[i * 2 + 1] << 8;
        switch (file->format) {
        case D3DFMT_A8R8G8B8:
        case D3DFMT_X8R8G8B8:
            memcpy(pixel, from + i * 4, 4);
            if (file->format == D3DFMT_X8R8G8B8)
                pixel[3] = 255;
            break;
        case D3DFMT_R8G8B8:
            memcpy(pixel, from + i * 3, 3);
            pixel[3] = 255;
            break;
        case D3DFMT_L8:
            memset(pixel, from[i], 3);
            pixel[3] = 255;
            break;
        case D3DFMT_R5G6B5:
            memcpy(pixel, (const uint8_t[]){(uint8_t)((value & 31) * 255 / 31), (uint8_t)((value >> 5 & 63) * 255 / 63), (uint8_t)((value >> 11) * 255 / 31), 255}, 4);
            break;
        case D3DFMT_A1R5G5B5:
            memcpy(pixel, (const uint8_t[]){(uint8_t)((value & 31) * 255 / 31), (uint8_t)((value >> 5 & 31) * 255 / 31), (uint8_t)((value >> 10 & 31) * 255 / 31), value >> 15 ? 255 : 0}, 4);
            break;
        case D3DFMT_A4R4G4B4:
            memcpy(pixel, (const uint8_t[]){(uint8_t)((value & 15) * 17), (uint8_t)((value >> 4 & 15) * 17), (uint8_t)((value >> 8 & 15) * 17), (uint8_t)((value >> 12) * 17)}, 4);
            break;
        default:
            SDL_free(to);
            return NULL;
        }
    }
    return to;
}

static uint8_t *resize(uint8_t *from, UINT width, UINT height, UINT new_width, UINT new_height)
{
    if (!from || (width == new_width && height == new_height))
        return from;
    SDL_Surface *old = SDL_CreateSurfaceFrom((int)width, (int)height, SDL_PIXELFORMAT_ARGB8888, from, (int)width * 4);
    SDL_SetSurfaceBlendMode(old, SDL_BLENDMODE_NONE);
    SDL_Surface *made = old ? SDL_ScaleSurface(old, (int)new_width, (int)new_height, SDL_SCALEMODE_LINEAR) : NULL;
    uint8_t *to = made ? SDL_malloc((size_t)new_width * new_height * 4) : NULL;
    for (UINT y = 0; to && y < new_height; y++)
        memcpy(to + (size_t)y * new_width * 4, (const uint8_t *)made->pixels + (size_t)y * (size_t)made->pitch, (size_t)new_width * 4);
    SDL_DestroySurface(made);
    SDL_DestroySurface(old);
    SDL_free(from);
    return to;
}

static void halve(uint8_t *pixels, UINT width, UINT height)
{
    const UINT across = SDL_max(width / 2, 1), down = SDL_max(height / 2, 1);
    const size_t right = width > 1 ? 4 : 0, below = height > 1 ? (size_t)width * 4 : 0;
    for (UINT y = 0; y < down; y++)
        for (UINT x = 0; x < across; x++) {
            const uint8_t *at = pixels + ((size_t)y * 2 * width + x * 2) * 4;
            uint8_t *to = pixels + ((size_t)y * across + x) * 4;
            for (int c = 0; c < 4; c++)
                to[c] = (uint8_t)((at[c] + at[c + right] + at[c + below] + at[c + right + below] + 2) / 4);
        }
}

static bool put_rows(IDirect3DTexture9 *texture, UINT level, const uint8_t *from, UINT pitch, UINT rows)
{
    D3DLOCKED_RECT locked;
    if (FAILED(IDirect3DTexture9_LockRect(texture, level, &locked, NULL, 0)))
        return false;
    for (UINT y = 0; y < rows; y++)
        memcpy((uint8_t *)locked.pBits + y * (UINT)locked.Pitch, from + y * pitch, pitch);
    IDirect3DTexture9_UnlockRect(texture, level);
    return true;
}

static bool copy_levels(const picture_file_t *file, IDirect3DTexture9 *texture)
{
    bool ok = true;
    for (UINT i = 0; ok && i < IDirect3DTexture9_GetLevelCount(texture); i++) {
        UINT width = SDL_max(file->width >> i, 1), height = SDL_max(file->height >> i, 1);
        ok = put_rows(texture, i, file->data[i], pitch_of(file->format, width), rows_of(file->format, height));
    }
    return ok;
}

static bool make_levels(const picture_file_t *file, IDirect3DTexture9 *texture)
{
    D3DSURFACE_DESC shape;
    IDirect3DTexture9_GetLevelDesc(texture, 0, &shape);
    UINT width = shape.Width, height = shape.Height;
    uint8_t *pixels = resize(unpack(file), file->width, file->height, width, height);
    bool ok = pixels != NULL;
    for (UINT i = 0; ok && i < IDirect3DTexture9_GetLevelCount(texture); i++) {
        ok = put_rows(texture, i, pixels, width * 4, height);
        halve(pixels, width, height);
        width = SDL_max(width / 2, 1);
        height = SDL_max(height / 2, 1);
    }
    SDL_free(pixels);
    return ok;
}

static UINT next_power(UINT size)
{
    UINT power = 1;
    while (power < size)
        power *= 2;
    return power;
}

static UINT wanted_size(uint32_t wanted, UINT in_file)
{
    if (wanted == FROM_FILE || wanted == SAME_SIZE)
        return in_file;
    return wanted && wanted != USUAL ? wanted : next_power(in_file);
}

typedef struct {
    uint32_t device, data, size, width, height, levels, usage, format, pool, filter, level_filter, key, info, palette, texture;
} wanted_t;

static HRESULT load(const wanted_t *wanted, const uint8_t *data, size_t size)
{
    picture_file_t file = {0};
    IDirect3DTexture9 *texture = NULL;
    UINT skipped = wanted->level_filter == USUAL ? 0 : wanted->level_filter >> 26 & 31;
    if (!read_dds(&file, data, size, skipped) && !read_other(&file, data, size)) {
        log_line("a picture of %u bytes cannot be read", (unsigned)size);
        return D3DERR_INVALIDCALL;
    }
    D3DFORMAT format = !wanted->format || wanted->format == USUAL || wanted->format == FROM_FILE ? file.format : (D3DFORMAT)wanted->format;
    UINT width = wanted_size(wanted->width, file.width), height = wanted_size(wanted->height, file.height), most = 1;
    if (bytes_of(format))
        format = D3DFMT_X8R8G8B8;
    while (SDL_max(width, height) >> most)
        most++;
    UINT levels = wanted->levels == FROM_FILE ? file.levels : !wanted->levels || wanted->levels == USUAL ? most : SDL_min(wanted->levels, most);
    bool same = format == file.format && width == file.width && height == file.height, colors = format == D3DFMT_A8R8G8B8 || format == D3DFMT_X8R8G8B8;
    if (levels > file.levels && !colors)
        levels = file.levels;
    if ((!same && !colors) || wanted->key)
        log_line("a picture becomes something that is not known: format %u, %u x %u, color key %08X", (unsigned)format, width, height, wanted->key);
    HRESULT result = IDirect3DDevice9_CreateTexture((IDirect3DDevice9 *)guest_object_host(wanted->device), width, height, levels, wanted->usage, format, wanted->pool, &texture, NULL);
    bool ok = SUCCEEDED(result) && (same && levels <= file.levels ? copy_levels(&file, texture) : colors && make_levels(&file, texture));
    if (SUCCEEDED(result) && !ok) {
        IDirect3DTexture9_Release(texture);
        result = D3DERR_INVALIDCALL;
    }
    stbi_image_free(file.owned);
    if (ok)
        MEM32(wanted->texture) = guest_object(GUEST_TEXTURE, texture);
    return result;
}

FUNCTION(D3DXCreateTextureFromFileInMemoryEx, 15)
{
    wanted_t wanted;
    memcpy(&wanted, guest_pointer(g_esp + 4), sizeof wanted);
    MEM32(wanted.texture) = 0;
    RETURN(load(&wanted, guest_pointer(wanted.data), wanted.size));
}

FUNCTION(D3DXCreateTextureFromFileExA, 14)
{
    char path[MAX_PATH];
    size_t size = 0;
    wanted_t wanted = {A32(0), 0, 0, A32(2), A32(3), A32(4), A32(5), A32(6), A32(7), A32(8), A32(9), A32(10), A32(11), A32(12), A32(13)};
    uint8_t *data = hle_host_path(ASTR(1), path, sizeof path) ? SDL_LoadFile(path, &size) : NULL;
    MEM32(wanted.texture) = 0;
    HRESULT result = data ? load(&wanted, data, size) : D3DERR_NOTFOUND;
    SDL_free(data);
    RETURN(result);
}

FUNCTION(D3DXCreateTexture, 8)
{
    IDirect3DTexture9 *texture = NULL;
    UINT width = A32(1) == USUAL ? 256 : A32(1), height = A32(2) == USUAL ? 256 : A32(2);
    D3DFORMAT format = A32(5) ? A32(5) : D3DFMT_A8R8G8B8;
    if (picture_kind(format) == SDL_GPU_TEXTUREFORMAT_INVALID)
        format = D3DFMT_A8R8G8B8;
    HRESULT result = IDirect3DDevice9_CreateTexture((IDirect3DDevice9 *)OBJECT(0), width, height, A32(3) == USUAL ? 0 : A32(3), A32(4), format, A32(6), &texture, NULL);
    MEM32(A32(7)) = SUCCEEDED(result) ? guest_object(GUEST_TEXTURE, texture) : 0;
    RETURN(result);
}

static bool read_level(IDirect3DTexture9 *texture, UINT level, const D3DSURFACE_DESC *shape, uint8_t *to)
{
    IDirect3DDevice9 *device = NULL;
    IDirect3DSurface9 *surface = NULL, *copy = NULL;
    D3DLOCKED_RECT locked;
    IDirect3DTexture9_GetSurfaceLevel(texture, level, &surface);
    if (shape->Usage & D3DUSAGE_RENDERTARGET && SUCCEEDED(IDirect3DTexture9_GetDevice(texture, &device)) &&
        SUCCEEDED(IDirect3DDevice9_CreateOffscreenPlainSurface(device, shape->Width, shape->Height, shape->Format, D3DPOOL_SYSTEMMEM, &copy, NULL)))
        IDirect3DDevice9_GetRenderTargetData(device, surface, copy);
    IDirect3DSurface9 *from = copy ? copy : surface;
    bool ok = from && SUCCEEDED(IDirect3DSurface9_LockRect(from, &locked, NULL, D3DLOCK_READONLY));
    UINT pitch = pitch_of(shape->Format, shape->Width);
    for (UINT y = 0; ok && y < rows_of(shape->Format, shape->Height); y++)
        memcpy(to + y * pitch, (const uint8_t *)locked.pBits + y * (UINT)locked.Pitch, pitch);
    if (ok)
        IDirect3DSurface9_UnlockRect(from);
    if (copy)
        IDirect3DSurface9_Release(copy);
    if (surface)
        IDirect3DSurface9_Release(surface);
    if (device)
        IDirect3DDevice9_Release(device);
    return ok;
}

static uint8_t *write_dds(IDirect3DTexture9 *texture, size_t *size)
{
    D3DSURFACE_DESC shape;
    UINT levels = IDirect3DTexture9_GetLevelCount(texture);
    *size = DDS_HEADER;
    for (UINT i = 0; i < levels; i++) {
        IDirect3DTexture9_GetLevelDesc(texture, i, &shape);
        *size += (size_t)pitch_of(shape.Format, shape.Width) * rows_of(shape.Format, shape.Height);
    }
    uint8_t *file = SDL_calloc(1, *size);
    IDirect3DTexture9_GetLevelDesc(texture, 0, &shape);
    bool packed = shape.Format == D3DFMT_DXT1 || shape.Format == D3DFMT_DXT3 || shape.Format == D3DFMT_DXT5, wide = shape.Format == D3DFMT_A8R8G8B8 || shape.Format == D3DFMT_X8R8G8B8;
    if (!file || (!packed && !wide)) {
        log_line("a picture of format %u cannot be written", (unsigned)shape.Format);
        SDL_free(file);
        return NULL;
    }
    dds_t *header = (dds_t *)file;
    *header = (dds_t){.magic = DDS_MAGIC, .size = 124, .flags = packed ? 0xA1007 : 0x2100F, .height = shape.Height, .width = shape.Width, .pitch = pitch_of(shape.Format, shape.Width) * (packed ? rows_of(shape.Format, shape.Height) : 1),
                      .levels = levels, .pixel_size = 32, .pixel_flags = packed ? DDS_FOURCC : DDS_RGB | (shape.Format == D3DFMT_A8R8G8B8), .fourcc = packed ? (uint32_t)shape.Format : 0, .caps = 0x401008};
    if (wide) {
        header->bits = 32;
        header->red = 0xFF0000;
        header->green = 0xFF00;
        header->blue = 0xFF;
        header->alpha = shape.Format == D3DFMT_A8R8G8B8 ? 0xFF000000 : 0;
    }
    size_t at = DDS_HEADER;
    for (UINT i = 0; i < levels; i++) {
        IDirect3DTexture9_GetLevelDesc(texture, i, &shape);
        if (!read_level(texture, i, &shape, file + at)) {
            SDL_free(file);
            return NULL;
        }
        at += (size_t)pitch_of(shape.Format, shape.Width) * rows_of(shape.Format, shape.Height);
    }
    return file;
}

FUNCTION(D3DXSaveTextureToFileInMemory, 4)
{
    size_t size;
    uint8_t *file = write_dds(OBJECT(2), &size);
    MEM32(A32(0)) = file ? give_bytes(file, (uint32_t)size) : 0;
    SDL_free(file);
    RETURN(file ? D3D_OK : D3DERR_INVALIDCALL);
}

FUNCTION(D3DXSaveTextureToFileA, 4)
{
    char path[MAX_PATH];
    size_t size;
    uint8_t *file = write_dds(OBJECT(2), &size);
    hle_host_path_for_write(ASTR(0), path, sizeof path, 0);
    bool ok = file && SDL_SaveFile(path, file, size);
    hle_path_changed();
    SDL_free(file);
    RETURN(ok ? D3D_OK : D3DERR_INVALIDCALL);
}

FUNCTION(D3DXMatrixMultiply, 3)
{
    const float *left = APTR(1), *right = APTR(2);
    float product[16];
    for (int i = 0; i < 16; i++)
        product[i] = left[i / 4 * 4] * right[i % 4] + left[i / 4 * 4 + 1] * right[4 + i % 4] + left[i / 4 * 4 + 2] * right[8 + i % 4] + left[i / 4 * 4 + 3] * right[12 + i % 4];
    memcpy(APTR(0), product, sizeof product);
    RETURN(A32(0));
}

FUNCTION(D3DXMatrixTranspose, 2)
{
    const float *from = APTR(1);
    float turned[16];
    for (int i = 0; i < 16; i++)
        turned[i] = from[i % 4 * 4 + i / 4];
    memcpy(APTR(0), turned, sizeof turned);
    RETURN(A32(0));
}

FUNCTION(D3DXMatrixInverse, 3)
{
    const float *m = APTR(2);
    double pairs[12], inverse[16];
    for (int i = 0; i < 6; i++) {
        static const int first[6] = {0, 0, 0, 1, 1, 2}, second[6] = {1, 2, 3, 2, 3, 3};
        pairs[i] = (double)m[first[i]] * m[4 + second[i]] - (double)m[second[i]] * m[4 + first[i]];
        pairs[6 + i] = (double)m[8 + first[i]] * m[12 + second[i]] - (double)m[8 + second[i]] * m[12 + first[i]];
    }
    const double *s = pairs, *c = pairs + 6;
    double determinant = s[0] * c[5] - s[1] * c[4] + s[2] * c[3] + s[3] * c[2] - s[4] * c[1] + s[5] * c[0];
    if (A32(1))
        MEMF(A32(1)) = (float)determinant;
    if (determinant == 0.0)
        RETURN(0);
    inverse[0] = m[5] * c[5] - m[6] * c[4] + m[7] * c[3];
    inverse[1] = -m[1] * c[5] + m[2] * c[4] - m[3] * c[3];
    inverse[2] = m[13] * s[5] - m[14] * s[4] + m[15] * s[3];
    inverse[3] = -m[9] * s[5] + m[10] * s[4] - m[11] * s[3];
    inverse[4] = -m[4] * c[5] + m[6] * c[2] - m[7] * c[1];
    inverse[5] = m[0] * c[5] - m[2] * c[2] + m[3] * c[1];
    inverse[6] = -m[12] * s[5] + m[14] * s[2] - m[15] * s[1];
    inverse[7] = m[8] * s[5] - m[10] * s[2] + m[11] * s[1];
    inverse[8] = m[4] * c[4] - m[5] * c[2] + m[7] * c[0];
    inverse[9] = -m[0] * c[4] + m[1] * c[2] - m[3] * c[0];
    inverse[10] = m[12] * s[4] - m[13] * s[2] + m[15] * s[0];
    inverse[11] = -m[8] * s[4] + m[9] * s[2] - m[11] * s[0];
    inverse[12] = -m[4] * c[3] + m[5] * c[1] - m[6] * c[0];
    inverse[13] = m[0] * c[3] - m[1] * c[1] + m[2] * c[0];
    inverse[14] = -m[12] * s[3] + m[13] * s[1] - m[14] * s[0];
    inverse[15] = m[8] * s[3] - m[9] * s[1] + m[10] * s[0];
    float *out = APTR(0);
    for (int i = 0; i < 16; i++)
        out[i] = (float)(inverse[i] / determinant);
    RETURN(A32(0));
}

FUNCTION(D3DXMatrixReflect, 2)
{
    const float *plane = APTR(1);
    float length = sqrtf(plane[0] * plane[0] + plane[1] * plane[1] + plane[2] * plane[2]), p[4], *out = APTR(0);
    for (int i = 0; i < 4; i++)
        p[i] = length > 0.0f ? plane[i] / length : 0.0f;
    for (int i = 0; i < 16; i++)
        out[i] = (i / 4 == i % 4 ? 1.0f : 0.0f) - (i % 4 < 3 ? 2.0f * p[i / 4] * p[i % 4] : 0.0f);
    RETURN(A32(0));
}

FUNCTION(D3DXComputeBoundingBox, 5)
{
    const uint8_t *from = APTR(0);
    float *lowest = APTR(3), *highest = APTR(4);
    for (uint32_t i = 0; i < A32(1); i++, from += A32(2))
        for (int c = 0; c < 3; c++) {
            float value = ((const float *)from)[c];
            lowest[c] = i ? SDL_min(lowest[c], value) : value;
            highest[c] = i ? SDL_max(highest[c], value) : value;
        }
    RETURN(D3D_OK);
}

static void cross(const float *a, const float *b, float *out)
{
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

static float dot(const float *a, const float *b)
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

FUNCTION(D3DXIntersectTri, 8)
{
    const float *corner = APTR(0), *second = APTR(1), *third = APTR(2), *from = APTR(3), *along = APTR(4);
    float one[3], two[3], away[3], p[3], q[3];
    for (int i = 0; i < 3; i++) {
        one[i] = second[i] - corner[i];
        two[i] = third[i] - corner[i];
        away[i] = from[i] - corner[i];
    }
    cross(along, two, p);
    float size = dot(one, p);
    if (size == 0.0f)
        RETURN(0);
    cross(away, one, q);
    float u = dot(away, p) / size, v = dot(along, q) / size, distance = dot(two, q) / size;
    if (u < 0.0f || v < 0.0f || u + v > 1.0f || distance < 0.0f)
        RETURN(0);
    const float found[3] = {u, v, distance};
    for (int i = 0; i < 3; i++)
        if (A32(5 + i))
            MEMF(A32(5 + i)) = found[i];
    RETURN(1);
}

METHOD(target, QueryInterface, 3)
{
    RETURN(E_NOINTERFACE);
}

METHOD(target, AddRef, 1)
{
    RETURN(++((target_t *)SELF)->references);
}

METHOD(target, Release, 1)
{
    target_t *target = SELF;
    LONG left = --target->references;
    if (!left) {
        if (target->depth)
            IDirect3DSurface9_Release(target->depth);
        guest_object_gone(target);
        SDL_free(target);
    }
    RETURN(left);
}

METHOD(target, BeginScene, 3)
{
    target_t *target = SELF;
    IDirect3DDevice9 *device = target->device;
    if (target->has_depth && !target->depth)
        IDirect3DDevice9_CreateDepthStencilSurface(device, target->width, target->height, target->depth_format, D3DMULTISAMPLE_NONE, 0, FALSE, &target->depth, NULL);
    IDirect3DDevice9_GetRenderTarget(device, 0, &target->kept_target);
    if (FAILED(IDirect3DDevice9_GetDepthStencilSurface(device, &target->kept_depth)))
        target->kept_depth = NULL;
    IDirect3DDevice9_GetViewport(device, &target->kept_view);
    HRESULT result = IDirect3DDevice9_SetRenderTarget(device, 0, OBJECT(1));
    IDirect3DDevice9_SetDepthStencilSurface(device, target->depth);
    const D3DVIEWPORT9 whole = {0, 0, target->width, target->height, 0.0f, 1.0f}, *view = APTR(2);
    IDirect3DDevice9_SetViewport(device, view ? view : &whole);
    RETURN(SUCCEEDED(result) ? IDirect3DDevice9_BeginScene(device) : result);
}

METHOD(target, EndScene, 2)
{
    target_t *target = SELF;
    IDirect3DDevice9 *device = target->device;
    HRESULT result = IDirect3DDevice9_EndScene(device);
    IDirect3DDevice9_SetRenderTarget(device, 0, target->kept_target);
    IDirect3DDevice9_SetDepthStencilSurface(device, target->kept_depth);
    IDirect3DDevice9_SetViewport(device, &target->kept_view);
    if (target->kept_target)
        IDirect3DSurface9_Release(target->kept_target);
    if (target->kept_depth)
        IDirect3DSurface9_Release(target->kept_depth);
    target->kept_target = target->kept_depth = NULL;
    RETURN(result);
}

METHOD(target, OnLostDevice, 1)
{
    target_t *target = SELF;
    if (target->depth)
        IDirect3DSurface9_Release(target->depth);
    target->depth = NULL;
    RETURN(D3D_OK);
}

METHOD(target, OnResetDevice, 1)
{
    RETURN(D3D_OK);
}

FUNCTION(D3DXCreateRenderToSurface, 7)
{
    target_t *target = SDL_calloc(1, sizeof *target);
    *target = (target_t){.device = OBJECT(0), .references = 1, .width = A32(1), .height = A32(2), .format = A32(3), .has_depth = (BOOL)A32(4), .depth_format = A32(5)};
    MEM32(A32(6)) = guest_object(GUEST_TARGET, target);
    RETURN(D3D_OK);
}

void pictures_register(void)
{
    static const method_t bytes[] = {{"QueryInterface", 0, bytes_QueryInterface}, {"AddRef", 1, bytes_AddRef}, {"Release", 2, bytes_Release}, {"GetBufferPointer", 3, bytes_GetBufferPointer},
                                     {"GetBufferSize", 4, bytes_GetBufferSize}, {0}};
    static const method_t target[] = {{"QueryInterface", 0, target_QueryInterface}, {"AddRef", 1, target_AddRef}, {"Release", 2, target_Release}, {"BeginScene", 5, target_BeginScene},
                                      {"EndScene", 6, target_EndScene}, {"OnLostDevice", 7, target_OnLostDevice}, {"OnResetDevice", 8, target_OnResetDevice}, {0}};
    static const win32hle_shim functions[] = {
        ENTRY(D3DXAssembleShader), ENTRY(D3DXCreateEffectFromFileA), ENTRY(D3DXCreateEffect), ENTRY(D3DXCreateTextureFromFileInMemoryEx), ENTRY(D3DXCreateTextureFromFileExA), ENTRY(D3DXCreateTexture),
        ENTRY(D3DXSaveTextureToFileInMemory), ENTRY(D3DXSaveTextureToFileA), ENTRY(D3DXMatrixMultiply), ENTRY(D3DXMatrixTranspose), ENTRY(D3DXMatrixInverse), ENTRY(D3DXMatrixReflect),
        ENTRY(D3DXComputeBoundingBox), ENTRY(D3DXIntersectTri), ENTRY(D3DXCreateRenderToSurface), {0}};
    objects_add(GUEST_BYTES, "ID3DXBuffer", bytes);
    objects_add(GUEST_TARGET, "ID3DXRenderToSurface", target);
    win32hle_register(functions);
}
