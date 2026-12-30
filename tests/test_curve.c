#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "curve.h"
#include "effects.h"

#define WIDTH 256
#define HEIGHT 4
#define BAR 1

static int failures;

static void expect(const char *what, bool right)
{
    if (right)
        return;
    printf("wrong: %s\n", what);
    failures++;
}

void log_line(const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    vprintf(format, arguments);
    va_end(arguments);
    putchar('\n');
}

SDL_GPUShader *effects_shader(SDL_GPUDevice *device, bool vertex, Uint32 samplers, Uint32 blocks, const unsigned char *spirv, size_t spirv_size, const unsigned char *dxbc, size_t dxbc_size, const unsigned char *msl, size_t msl_size)
{
    SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(device);
    bool vulkan = formats & SDL_GPU_SHADERFORMAT_SPIRV, direct = formats & SDL_GPU_SHADERFORMAT_DXBC;
    return SDL_CreateGPUShader(device, &(SDL_GPUShaderCreateInfo){.stage = vertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT, .num_samplers = samplers, .num_uniform_buffers = blocks,
                                .format = vulkan ? SDL_GPU_SHADERFORMAT_SPIRV : direct ? SDL_GPU_SHADERFORMAT_DXBC : SDL_GPU_SHADERFORMAT_MSL, .code = vulkan ? spirv : direct ? dxbc : msl,
                                .code_size = vulkan ? spirv_size : direct ? dxbc_size : msl_size, .entrypoint = vulkan || direct ? "main" : "main0"});
}

static SDL_GPUTexture *texture(SDL_GPUDevice *device, int height, SDL_GPUTextureUsageFlags usage)
{
    return SDL_CreateGPUTexture(device, &(SDL_GPUTextureCreateInfo){.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, .width = WIDTH, .height = (Uint32)height, .layer_count_or_depth = 1, .num_levels = 1, .usage = usage});
}

static int bent_by_the_game(int value)
{
    return (int)(SDL_clamp((value * 1.1f - 5.0f) * 256.0f, 0.0f, 65535.0f) / 257.0f + 0.5f);
}

static void test_picture(SDL_GPUDevice *device)
{
    const RECT place = {0, BAR, WIDTH, HEIGHT - BAR};
    SDL_GPUTexture *from = texture(device, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER), *to = texture(device, HEIGHT, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET);
    SDL_GPUTransferBuffer *up = SDL_CreateGPUTransferBuffer(device, &(SDL_GPUTransferBufferCreateInfo){SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, WIDTH * 4});
    SDL_GPUTransferBuffer *down = SDL_CreateGPUTransferBuffer(device, &(SDL_GPUTransferBufferCreateInfo){SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, WIDTH * HEIGHT * 4});
    Uint8 *pixels = SDL_MapGPUTransferBuffer(device, up, false);
    for (int i = 0; i < WIDTH * 4; i++)
        pixels[i] = (Uint8)(i / 4);
    SDL_UnmapGPUTransferBuffer(device, up);
    SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(device);
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(commands);
    SDL_UploadToGPUTexture(copy, &(SDL_GPUTextureTransferInfo){.transfer_buffer = up}, &(SDL_GPUTextureRegion){.texture = from, .w = WIDTH, .h = 1, .d = 1}, false);
    SDL_EndGPUCopyPass(copy);
    expect("the curve is drawn", curve_draw(device, commands, from, to, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, &place));
    copy = SDL_BeginGPUCopyPass(commands);
    SDL_DownloadFromGPUTexture(copy, &(SDL_GPUTextureRegion){.texture = to, .w = WIDTH, .h = HEIGHT, .d = 1}, &(SDL_GPUTextureTransferInfo){.transfer_buffer = down});
    SDL_EndGPUCopyPass(copy);
    SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(commands);
    SDL_WaitForGPUFences(device, true, &fence, 1);
    pixels = SDL_MapGPUTransferBuffer(device, down, false);
    int worst = 0, bars = 0;
    for (int x = 0; x < WIDTH; x++) {
        worst = SDL_max(worst, SDL_abs(pixels[(WIDTH + x) * 4 + 1] - bent_by_the_game(x)));
        bars = SDL_max(bars, pixels[x * 4 + 1] + pixels[((HEIGHT - 1) * WIDTH + x) * 4 + 1]);
    }
    expect("every step of grey follows the curve", worst <= 1);
    expect("the bars stay black", bars == 0);
}

int main(void)
{
    D3DGAMMARAMP ramp, straight;
    float steps[256][4];
    for (int i = 0; i < 256; i++) {
        ramp.red[i] = ramp.green[i] = ramp.blue[i] = (WORD)SDL_clamp((i * 1.1f - 5.0f) * 256.0f, 0.0f, 65535.0f);
        straight.red[i] = straight.green[i] = straight.blue[i] = (WORD)(i * 257);
    }
    curve_steps(&ramp, steps);
    expect("dark stays dark", steps[0][0] == 0.0f && steps[4][1] == 0.0f);
    expect("bright stays bright", steps[255][2] == 1.0f && steps[250][0] == 1.0f);
    curve_set(&straight);
    expect("a straight line needs no drawing", !curve_draw(NULL, NULL, NULL, NULL, 0, NULL));
    curve_set(&ramp);
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy,windows,cocoa");
    SDL_GPUDevice *device = SDL_Init(SDL_INIT_VIDEO) ? SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXBC | SDL_GPU_SHADERFORMAT_MSL, false, NULL) : NULL;
    if (device)
        test_picture(device);
    else
        printf("no graphics card here, the picture was not tested: %s\n", SDL_GetError());
    printf(failures ? "%d wrong\n" : "all right\n", failures);
    return failures != 0;
}
