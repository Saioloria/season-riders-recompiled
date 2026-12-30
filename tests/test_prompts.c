#define COBJMACROS
#include <SDL3/SDL.h>
#include <d3d9.h>
#include <stdio.h>
#include <string.h>

#include "direct3d.h"
#include "engine_info.h"
#include "native32.h"
#include "options.h"
#include "prompts.h"

#define WIDTH 784
#define HEIGHT 561
#define FRAMES 5
#define SIZE 64
#define NO_DISPLAY 77
#define BACKGROUND 0xFF204060

const engine_info_t engine_info = {0};
const recomp_dispatch_entry_t recomp_dispatch_table[] = {{0}};
const uint32_t recomp_dispatch_count = 0;

static const char *path;

static DWORD WINAPI take_picture(LPVOID unused)
{
    (void)unused;
    direct3d_request_picture(path, NULL);
    return 0;
}

static void show_frame(IDirect3DDevice9 *device)
{
    MSG message;
    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE))
        DispatchMessageA(&message);
    IDirect3DDevice9_Clear(device, 0, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, BACKGROUND, 1.0f, 0);
    IDirect3DDevice9_BeginScene(device);
    IDirect3DDevice9_EndScene(device);
    direct3d_keep_hooks();
    prompts_clear();
    prompts_add("south", WIDTH / 4, HEIGHT / 2, SIZE);
    prompts_add("east", WIDTH * 3 / 4, HEIGHT / 2, SIZE);
    IDirect3DDevice9_Present(device, NULL, NULL, NULL, NULL);
}

static int count_changed(const DWORD *pixels, int center)
{
    int changed = 0;
    for (int y = (HEIGHT - SIZE) / 2; y < (HEIGHT + SIZE) / 2; y++)
        for (int x = center - SIZE / 2; x < center + SIZE / 2; x++)
            changed += (pixels[y * WIDTH + x] & 0xFFFFFF) != (BACKGROUND & 0xFFFFFF);
    return changed;
}

static int check_picture(void)
{
    static DWORD pixels[WIDTH * HEIGHT];
    FILE *file;
    if (fopen_s(&file, path, "rb")) {
        puts("no picture was taken");
        return 1;
    }
    fseek(file, sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER), SEEK_SET);
    size_t read = fread(pixels, sizeof pixels[0], WIDTH * HEIGHT, file);
    fclose(file);
    int left = count_changed(pixels, WIDTH / 4), right = count_changed(pixels, WIDTH * 3 / 4);
    printf("%zu pixels, %d and %d of %d belong to the buttons\n", read, left, right, SIZE * SIZE);
    return left < SIZE * SIZE / 4 || right < SIZE * SIZE / 4;
}

static bool create_managed(IDirect3DDevice9 *device)
{
    IDirect3DTexture9 *texture = NULL;
    HRESULT result = IDirect3DDevice9_CreateTexture(device, SIZE, SIZE, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &texture,
                                                    NULL);
    if (texture)
        IDirect3DTexture9_Release(texture);
    printf("texture after a state block: %08lX\n", result);
    return SUCCEEDED(result);
}

static bool resize_with_buffer(IDirect3DDevice9 *device, D3DPRESENT_PARAMETERS parameters)
{
    IDirect3DVertexBuffer9 *buffer = NULL;
    IDirect3DDevice9_CreateVertexBuffer(device, 4096, D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY, 0, D3DPOOL_DEFAULT, &buffer,
                                        NULL);
    parameters.BackBufferWidth = WIDTH / 2;
    HRESULT smaller = IDirect3DDevice9_Reset(device, &parameters);
    parameters.BackBufferWidth = WIDTH;
    HRESULT back = IDirect3DDevice9_Reset(device, &parameters);
    if (buffer)
        IDirect3DVertexBuffer9_Release(buffer);
    printf("change of size: %08lX, %08lX\n", smaller, back);
    return SUCCEEDED(smaller) && SUCCEEDED(back);
}

int main(int argc, char **argv)
{
    if (argc != 3)
        return 2;
    path = argv[1];
    options.seconds = !strcmp(argv[2], "test-run");
    options.original = !strcmp(argv[2], "original");
    remove(path);
    snprintf(options.user, sizeof options.user, "%s-user", path);
    SDL_CreateDirectory(options.user);
    HWND window = CreateWindowA("STATIC", "prompts", WS_POPUP, 0, 0, WIDTH, HEIGHT, NULL, NULL, NULL, NULL);
    IDirect3D9 *direct3d = direct3d_create(D3D_SDK_VERSION);
    IDirect3DDevice9 *device = NULL;
    D3DPRESENT_PARAMETERS parameters = {
        .BackBufferWidth = WIDTH, .BackBufferHeight = HEIGHT, .BackBufferFormat = D3DFMT_X8R8G8B8,
        .BackBufferCount = 1, .SwapEffect = D3DSWAPEFFECT_DISCARD, .hDeviceWindow = window, .Windowed = TRUE,
        .EnableAutoDepthStencil = TRUE, .AutoDepthStencilFormat = D3DFMT_D24S8,
    };
    if (!direct3d || FAILED(IDirect3D9_CreateDevice(direct3d, D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window,
                                                    D3DCREATE_HARDWARE_VERTEXPROCESSING | D3DCREATE_MULTITHREADED,
                                                    &parameters, &device))) {
        puts("no Direct3D here");
        return NO_DISPLAY;
    }
    show_frame(device);
    IDirect3DStateBlock9 *block;
    if (SUCCEEDED(IDirect3DDevice9_BeginStateBlock(device)) &&
        SUCCEEDED(IDirect3DDevice9_EndStateBlock(device, &block)))
        IDirect3DStateBlock9_Release(block);
    if (!options.original && !(create_managed(device) && resize_with_buffer(device, parameters)))
        return 1;
    HANDLE thread = CreateThread(NULL, 0, take_picture, NULL, 0, NULL);
    for (int i = 0; i < FRAMES || (thread && WaitForSingleObject(thread, 10) == WAIT_TIMEOUT); i++)
        show_frame(device);
    int result = check_picture();
    IDirect3DDevice9_Release(device);
    IDirect3D9_Release(direct3d);
    return result;
}
