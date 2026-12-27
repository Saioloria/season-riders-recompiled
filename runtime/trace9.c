#define COBJMACROS
#include "trace9.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "log.h"
#include "options.h"
#include "vtable.h"

#define SEEN 8192

#define METHODS(X) \
    X(QueryInterface) X(AddRef) X(Release) X(TestCooperativeLevel) X(GetAvailableTextureMem) X(EvictManagedResources) \
    X(GetDirect3D) X(GetDeviceCaps) X(GetDisplayMode) X(GetCreationParameters) X(SetCursorProperties) X(SetCursorPosition) \
    X(ShowCursor) X(CreateAdditionalSwapChain) X(GetSwapChain) X(GetNumberOfSwapChains) X(Reset) X(Present) \
    X(GetBackBuffer) X(GetRasterStatus) X(SetDialogBoxMode) X(SetGammaRamp) X(GetGammaRamp) X(CreateTexture) \
    X(CreateVolumeTexture) X(CreateCubeTexture) X(CreateVertexBuffer) X(CreateIndexBuffer) X(CreateRenderTarget) X(CreateDepthStencilSurface) \
    X(UpdateSurface) X(UpdateTexture) X(GetRenderTargetData) X(GetFrontBufferData) X(StretchRect) X(ColorFill) \
    X(CreateOffscreenPlainSurface) X(SetRenderTarget) X(GetRenderTarget) X(SetDepthStencilSurface) X(GetDepthStencilSurface) X(BeginScene) \
    X(EndScene) X(Clear) X(SetTransform) X(GetTransform) X(MultiplyTransform) X(SetViewport) \
    X(GetViewport) X(SetMaterial) X(GetMaterial) X(SetLight) X(GetLight) X(LightEnable) \
    X(GetLightEnable) X(SetClipPlane) X(GetClipPlane) X(SetRenderState) X(GetRenderState) X(CreateStateBlock) \
    X(BeginStateBlock) X(EndStateBlock) X(SetClipStatus) X(GetClipStatus) X(GetTexture) X(SetTexture) \
    X(GetTextureStageState) X(SetTextureStageState) X(GetSamplerState) X(SetSamplerState) X(ValidateDevice) X(SetPaletteEntries) \
    X(GetPaletteEntries) X(SetCurrentTexturePalette) X(GetCurrentTexturePalette) X(SetScissorRect) X(GetScissorRect) X(SetSoftwareVertexProcessing) \
    X(GetSoftwareVertexProcessing) X(SetNPatchMode) X(GetNPatchMode) X(DrawPrimitive) X(DrawIndexedPrimitive) X(DrawPrimitiveUP) \
    X(DrawIndexedPrimitiveUP) X(ProcessVertices) X(CreateVertexDeclaration) X(SetVertexDeclaration) X(GetVertexDeclaration) X(SetFVF) \
    X(GetFVF) X(CreateVertexShader) X(SetVertexShader) X(GetVertexShader) X(SetVertexShaderConstantF) X(GetVertexShaderConstantF) \
    X(SetVertexShaderConstantI) X(GetVertexShaderConstantI) X(SetVertexShaderConstantB) X(GetVertexShaderConstantB) X(SetStreamSource) X(GetStreamSource) \
    X(SetStreamSourceFreq) X(GetStreamSourceFreq) X(SetIndices) X(GetIndices) X(CreatePixelShader) X(SetPixelShader) \
    X(GetPixelShader) X(SetPixelShaderConstantF) X(GetPixelShaderConstantF) X(SetPixelShaderConstantI) X(GetPixelShaderConstantI) X(SetPixelShaderConstantB) \
    X(GetPixelShaderConstantB) X(DrawRectPatch) X(DrawTriPatch) X(DeletePatch) X(CreateQuery)

enum {
#define NUMBER(name) M_##name,
    METHODS(NUMBER) COUNT
};

static const char *const names[] = {
#define NAME(name) #name,
    METHODS(NAME)};

static unsigned calls[COUNT];
static void *real[COUNT];
static struct {
    uint32_t what, first, second, third, count;
} seen[SEEN];
static DWORD format;
static IDirect3DVertexShader9 *vertex_shader;
static IDirect3DPixelShader9 *pixel_shader;
static IDirect3DVertexDeclaration9 *declaration;

static void note(uint32_t what, uint32_t first, uint32_t second, uint32_t third)
{
    uint32_t at = (what * 31 + first * 1009 + second * 9176 + third * 77) % SEEN;
    for (int i = 0; i < SEEN; i++, at = (at + 1) % SEEN) {
        if (seen[at].count && (seen[at].what != what || seen[at].first != first || seen[at].second != second || seen[at].third != third))
            continue;
        seen[at].what = what;
        seen[at].first = first;
        seen[at].second = second;
        seen[at].third = third;
        seen[at].count++;
        return;
    }
}

static void write_shader(const char *kind, const DWORD *code)
{
    static int number;
    char path[MAX_PATH + 40];
    int length = 1;
    while (code[length - 1] != 0xFFFF)
        length++;
    snprintf(path, sizeof path, "%s.%s%d.bin", options.log, kind, number++);
    FILE *file = fopen(path, "wb");
    if (!file)
        return;
    fwrite(code, sizeof *code, (size_t)length, file);
    fclose(file);
}

static void __cdecl watch(uint32_t method, const uint32_t *arguments)
{
    calls[method]++;
    const uint32_t *a = arguments + 1;
    switch (method) {
    case M_SetRenderState: note(method, a[0], a[1], 0); break;
    case M_SetTextureStageState: case M_SetSamplerState: note(method, a[0], a[1], a[2]); break;
    case M_SetFVF: format = a[0]; declaration = NULL; break;
    case M_SetVertexDeclaration: declaration = (IDirect3DVertexDeclaration9 *)(uintptr_t)a[0]; break;
    case M_SetVertexShader: vertex_shader = (IDirect3DVertexShader9 *)(uintptr_t)a[0]; break;
    case M_SetPixelShader: pixel_shader = (IDirect3DPixelShader9 *)(uintptr_t)a[0]; break;
    case M_CreateVertexShader: write_shader("vs", (const DWORD *)(uintptr_t)a[0]); break;
    case M_CreatePixelShader: write_shader("ps", (const DWORD *)(uintptr_t)a[0]); break;
    case M_CreateTexture: note(method, a[3], a[4], a[5]); break;
    case M_CreateVertexBuffer: note(method, a[1], a[2], a[3]); break;
    case M_CreateIndexBuffer: note(method, a[1], a[2], a[3]); break;
    case M_CreateRenderTarget: case M_CreateDepthStencilSurface: note(method, a[2], a[3], 0); break;
    case M_SetTransform: note(method, a[0], 0, 0); break;
    case M_SetLight: note(method, a[0], *(const uint32_t *)(uintptr_t)a[1], 0); break;
    case M_LightEnable: note(method, a[0], a[1], 0); break;
    case M_Clear: note(method, a[2], a[0], 0); break;
    case M_SetTexture: note(method, a[0], a[1] != 0, 0); break;
    case M_DrawPrimitive: case M_DrawIndexedPrimitive: case M_DrawPrimitiveUP: case M_DrawIndexedPrimitiveUP:
        note(method, a[0], declaration ? 0xDEC1u : format, (vertex_shader ? 1u : 0u) | (pixel_shader ? 2u : 0u));
        break;
    default: break;
    }
}

#define STUB(name) \
    static __declspec(naked) void stub_##name(void) \
    { \
        __asm pushad \
        __asm lea eax, [esp + 36] \
        __asm push eax \
        __asm push M_##name \
        __asm call watch \
        __asm add esp, 8 \
        __asm popad \
        __asm jmp dword ptr [real + M_##name * 4] \
    }
#pragma warning(disable : 4731)
METHODS(STUB)

void trace9_start(IDirect3DDevice9 *device)
{
    static void (*const stubs[])(void) = {
#define ENTRY(name) stub_##name,
        METHODS(ENTRY)};
    void **table = (void **)device->lpVtbl;
    for (int i = 3; i < COUNT; i++) {
        real[i] = table[i];
        vtable_replace(&table[i], (void *)(uintptr_t)stubs[i]);
    }
}

void trace9_report(void)
{
    for (int i = 0; i < COUNT; i++)
        if (calls[i])
            log_line("graphics call: %s %u", names[i], calls[i]);
    for (int i = 0; i < SEEN; i++)
        if (seen[i].count)
            log_line("graphics use: %s %u %08X %08X %u", names[seen[i].what], seen[i].first, seen[i].second, seen[i].third, seen[i].count);
}
