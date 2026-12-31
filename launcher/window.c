#include "window.h"

#include <string.h>

#include "dock.h"
#include "hidden.h"
#include "log.h"
#include "options.h"
#include "pictures.h"
#include "platform.h"
#include "preferences.h"
#include "ui.h"

#define STEP 16
#define POINTER_SIZE 27.0f
#define UNSEEN_ROW 1
#define DOCK_ICON_SHARE 0.8f

static SDL_Surface *pointer_picture;
static SDL_Cursor *pointer;
static int pointer_size;
static float pointer_density;

int window_good_width(int smallest, int largest)
{
    SDL_Rect desktop = {0, 0, 1920, 1080};
    int width = smallest;
    SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &desktop);
    for (int wanted = smallest; wanted <= largest; wanted += 320)
        if (wanted <= desktop.w * 3 / 4 && wanted * 9 / 16 <= desktop.h * 3 / 4)
            width = wanted;
    return SDL_min(width, SDL_min(desktop.w, desktop.h * 16 / 9) * 9 / 10);
}

static SDL_Window *open_with(const char *title, int width, SDL_WindowFlags flags, bool old)
{
    gl_old = old;
    SDL_GL_ResetAttributes();
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, old ? 0 : 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, old ? 0 : SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    SDL_Window *window = SDL_CreateWindow(title, width, width * 9 / 16, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN | SDL_WINDOW_HIGH_PIXEL_DENSITY | flags);
    SDL_GLContext context = window ? SDL_GL_CreateContext(window) : NULL;
    if (context && gl_load())
        return window;
    log_line("no OpenGL 3.%d: %s", old ? 0 : 3, SDL_GetError());
    if (context)
        SDL_GL_DestroyContext(context);
    SDL_DestroyWindow(window);
    return NULL;
}

SDL_Window *window_open(const char *title, int width, SDL_WindowFlags flags)
{
    const char *wanted = SDL_getenv("SEASON_RIDERS_OPENGL");
    SDL_Window *window = wanted ? NULL : open_with(title, width, flags, false);
    if (!window && (!wanted || !strcmp(wanted, "3.0")))
        window = open_with(title, width, flags, true);
    if (window)
        SDL_GL_SetSwapInterval(options.seconds ? 0 : 1);
    return window;
}

static void keep_shape(SDL_Window *window)
{
    if (!options.seconds)
        SDL_SetWindowAspectRatio(window, 16.0f / 9.0f, 16.0f / 9.0f);
}

void window_show_as(SDL_Window *window, int display)
{
    static SDL_Rect place;
    SDL_Rect screen;
    bool borderless = display == DISPLAY_BORDERLESS;
    if (!(SDL_GetWindowFlags(window) & (SDL_WINDOW_BORDERLESS | SDL_WINDOW_FULLSCREEN))) {
        if (display == DISPLAY_WINDOW) {
            keep_shape(window);
            return;
        }
        SDL_GetWindowPosition(window, &place.x, &place.y);
        SDL_GetWindowSize(window, &place.w, &place.h);
    }
    SDL_SetWindowAspectRatio(window, 0.0f, 0.0f);
    SDL_SetWindowFullscreen(window, false);
    SDL_SyncWindow(window);
    SDL_SetWindowBordered(window, !borderless);
    SDL_SetWindowSize(window, place.w, place.h);
    SDL_SetWindowPosition(window, place.x, place.y);
    if (hidden_window())
        return;
    if (borderless && SDL_GetDisplayBounds(SDL_GetDisplayForWindow(window), &screen)) {
        SDL_SetWindowPosition(window, screen.x, screen.y);
        SDL_SetWindowSize(window, screen.w, screen.h + UNSEEN_ROW);
    } else if (display == DISPLAY_FULLSCREEN) {
        SDL_SetWindowFullscreen(window, true);
    } else {
        keep_shape(window);
    }
    SDL_SyncWindow(window);
}

static SDL_Surface *icon_for_dock(SDL_Surface *picture)
{
    int width = (int)((float)picture->w * DOCK_ICON_SHARE), height = (int)((float)picture->h * DOCK_ICON_SHARE);
    SDL_Rect middle = {(picture->w - width) / 2, (picture->h - height) / 2, width, height};
    SDL_Surface *made = SDL_CreateSurface(picture->w, picture->h, SDL_PIXELFORMAT_ARGB8888);
    SDL_SetSurfaceBlendMode(picture, SDL_BLENDMODE_NONE);
    if (made)
        SDL_BlitSurfaceScaled(picture, NULL, made, &middle, SDL_SCALEMODE_LINEAR);
    return made;
}

void window_set_icon(SDL_Window *window)
{
    SDL_Surface *icon = pictures_decode("window.png"), *small = HAS_DOCK && icon ? icon_for_dock(icon) : NULL;
    if (icon)
        SDL_SetWindowIcon(window, small ? small : icon);
    SDL_DestroySurface(small);
    pictures_free(icon);
}

SDL_Surface *window_pointer_picture(SDL_Surface *picture, int size, float density)
{
    int width = SDL_max((int)((float)size / density + 0.5f), 1);
    SDL_Surface *small = SDL_ScaleSurface(picture, width, SDL_max(width * picture->h / picture->w, 1), SDL_SCALEMODE_LINEAR);
    if (!small || width == size)
        return small;
    SDL_Surface *sharp = SDL_ScaleSurface(picture, size, size * picture->h / picture->w, SDL_SCALEMODE_LINEAR);
    if (sharp)
        SDL_AddSurfaceAlternateImage(small, sharp);
    SDL_DestroySurface(sharp);
    return small;
}

void window_set_pointer(SDL_Window *window, float scale)
{
    float density = SDL_max(SDL_GetWindowPixelDensity(window), 1.0f);
    int size = (int)(POINTER_SIZE * scale + 0.5f);
    if (input.device == DEVICE_MOUSE)
        SDL_ShowCursor();
    else
        SDL_HideCursor();
    if (!pointer_picture || (size == pointer_size && density == pointer_density) || size < 8)
        return;
    SDL_Surface *surface = window_pointer_picture(pointer_picture, size, density);
    SDL_Cursor *made = surface ? SDL_CreateColorCursor(surface, (int)((float)surface->w * 0.095f), (int)((float)surface->w * 0.105f)) : NULL;
    if (made)
        log_line("pointer: %d x %d, density %.2f", surface->w, surface->h, density);
    SDL_DestroySurface(surface);
    pointer_size = size;
    pointer_density = density;
    if (!made) {
        log_line("the pointer stays the one of the system: %s", SDL_GetError());
        return;
    }
    SDL_SetCursor(made);
    SDL_DestroyCursor(pointer);
    pointer = made;
}

void window_prepare_pointer(void)
{
    SDL_Surface *picture = pictures_decode("pointer.png");
    pointer_picture = picture ? SDL_ConvertSurface(picture, SDL_PIXELFORMAT_ARGB8888) : NULL;
    pictures_free(picture);
    while (pointer_picture && pointer_picture->w > 128) {
        SDL_Surface *half = SDL_ScaleSurface(pointer_picture, pointer_picture->w / 2, pointer_picture->h / 2, SDL_SCALEMODE_LINEAR);
        if (!half)
            break;
        SDL_DestroySurface(pointer_picture);
        pointer_picture = half;
    }
}

SDL_FRect window_stage(int width, int height)
{
    float w = SDL_min((float)width, (float)height * 16.0f / 9.0f);
    w = (float)((int)w / STEP * STEP);
    float h = w * 9.0f / 16.0f;
    return (SDL_FRect){(float)(int)(((float)width - w) / 2), (float)(int)(((float)height - h) / 2), w, h};
}

bool window_wants_calm(void)
{
    return platform_wants_calm();
}

float window_steady(SDL_Window *window, float seconds)
{
    const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
    float frame = mode && mode->refresh_rate > 1.0f ? 1.0f / mode->refresh_rate : 0.0f, count = frame > 0.0f ? SDL_roundf(seconds / frame) : 0.0f;
    return count >= 1.0f && count <= 4.0f && SDL_fabsf(seconds - count * frame) < frame * 0.3f ? count * frame : seconds;
}

void window_save_picture(int width, int height, const char *path)
{
    SDL_Surface *surface = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_ABGR8888);
    gl.BindFramebuffer(GL_FRAMEBUFFER, gl_window);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, surface->pixels);
    SDL_FlipSurface(surface, SDL_FLIP_VERTICAL);
    log_line("picture %s: %s", path, SDL_SaveBMP(surface, path) ? "ok" : SDL_GetError());
    SDL_DestroySurface(surface);
}

bool window_show_outside(const char *url)
{
    if (options.seconds) {
        log_line("a test run does not open %s", url);
        return true;
    }
    return SDL_OpenURL(url);
}
