#include "mouse.h"

#include "display.h"
#include "log.h"
#include "options.h"

#define OUR_MESSAGE (WM_APP + 0x51)

static HWND game_window;
static WNDPROC game_procedure;
static SDL_Window *sdl_window;

static bool is_from_windows(UINT message)
{
    return message >= WM_LBUTTONDOWN && message <= WM_MOUSEHWHEEL;
}

static LRESULT CALLBACK filter(HWND window, UINT message, WPARAM wide, LPARAM value)
{
    static bool told;
    if (options.seconds && !told && message == OUR_MESSAGE && value == WM_LBUTTONDOWN) {
        told = true;
        log_line("the game gets the left mouse button");
    }
    if (message == OUR_MESSAGE)
        return CallWindowProcA(game_procedure, window, (UINT)value, wide, 0);
    if (sdl_window && is_from_windows(message))
        return 0;
    return CallWindowProcA(game_procedure, window, message, wide, message == WM_SIZE ? display_scaled(value) : value);
}

static UINT message_of(int button, bool down)
{
    switch (button) {
    case SDL_BUTTON_LEFT:
        return down ? WM_LBUTTONDOWN : WM_LBUTTONUP;
    case SDL_BUTTON_RIGHT:
        return down ? WM_RBUTTONDOWN : WM_RBUTTONUP;
    case SDL_BUTTON_MIDDLE:
        return down ? WM_MBUTTONDOWN : WM_MBUTTONUP;
    default:
        return 0;
    }
}

static bool SDLCALL pass_on(void *unused, SDL_Event *event)
{
    (void)unused;
    UINT message = 0;
    WPARAM wide = 0;
    if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN || event->type == SDL_EVENT_MOUSE_BUTTON_UP) {
        message = message_of(event->button.button, event->button.down);
    } else if (event->type == SDL_EVENT_MOUSE_WHEEL && event->wheel.y != 0.0f) {
        message = WM_MOUSEWHEEL;
        wide = MAKEWPARAM(0, (WORD)(SHORT)(event->wheel.y * WHEEL_DELTA));
    }
    if (message)
        SendMessageA(game_window, OUR_MESSAGE, wide, message);
    return true;
}

void mouse_prepare(HWND window)
{
    game_window = window;
    SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
    SDL_SetHint(SDL_HINT_MOUSE_EMULATE_WARP_WITH_RELATIVE, "0");
    SDL_SetHint(SDL_HINT_MOUSE_RELATIVE_SYSTEM_SCALE, "1");
    if (!options.original)
        game_procedure = (WNDPROC)(LONG_PTR)SetWindowLongPtrA(window, GWLP_WNDPROC, (LONG_PTR)filter);
}

void mouse_use_window(SDL_Window *window)
{
    if (game_procedure && !SDL_AddEventWatch(pass_on, NULL)) {
        log_line("SDL cannot pass on the mouse: %s", SDL_GetError());
        return;
    }
    sdl_window = window;
}

SDL_Window *mouse_window(void)
{
    return sdl_window;
}

void mouse_press(int button, bool down)
{
    if (game_procedure)
        PostMessageA(game_window, OUR_MESSAGE, 0, message_of(button, down));
    else
        PostMessageA(game_window, message_of(button, down), 0, 0);
}

static float scale_of_picture(void)
{
    float density = SDL_GetWindowPixelDensity(sdl_window);
    return display_scale() * (density > 0.0f ? density : 1.0f);
}

bool mouse_place(POINT *client, bool *inside)
{
    float x, y;
    int left, top, width, height;
    if (!sdl_window || !SDL_GetWindowPosition(sdl_window, &left, &top) ||
        !SDL_GetWindowSize(sdl_window, &width, &height))
        return false;
    SDL_GetGlobalMouseState(&x, &y);
    x -= (float)left;
    y -= (float)top;
    *inside = SDL_GetMouseFocus() == sdl_window && x >= 0.0f && y >= 0.0f && x < (float)width && y < (float)height;
    float scale = scale_of_picture();
    client->x = (LONG)SDL_floorf(x * scale);
    client->y = (LONG)SDL_floorf(y * scale);
    return true;
}

void mouse_warp(POINT client)
{
    if (!sdl_window)
        return;
    float scale = scale_of_picture();
    SDL_WarpMouseInWindow(sdl_window, SDL_ceilf((float)client.x / scale), SDL_ceilf((float)client.y / scale));
}

bool mouse_hold(float *x, float *y)
{
    *x = *y = 0.0f;
#ifdef _WIN32
    return false;
#else
    if (!sdl_window)
        return false;
    if (!SDL_GetWindowRelativeMouseMode(sdl_window)) {
        if (!SDL_SetWindowRelativeMouseMode(sdl_window, true))
            return false;
        SDL_GetRelativeMouseState(NULL, NULL);
    }
    float scale = scale_of_picture();
    SDL_GetRelativeMouseState(x, y);
    *x *= scale;
    *y *= scale;
    return true;
#endif
}

bool mouse_let_go(void)
{
    return sdl_window && SDL_GetWindowRelativeMouseMode(sdl_window) && SDL_SetWindowRelativeMouseMode(sdl_window, false);
}

SDL_MouseButtonFlags mouse_buttons(void)
{
    return sdl_window ? SDL_GetGlobalMouseState(NULL, NULL) : 0;
}
