#include "window.h"

#include "display.h"
#include "log.h"
#include "mouse.h"

SDL_Window *window_of(HWND handle)
{
    static SDL_Window *window;
    static HWND known;
    if (window && known == handle)
        return window;
    mouse_prepare(handle);
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        log_line("SDL video: %s", SDL_GetError());
        return NULL;
    }
    SDL_PropertiesID properties = SDL_CreateProperties();
    SDL_SetPointerProperty(properties, SDL_PROP_WINDOW_CREATE_WIN32_HWND_POINTER, handle);
    window = SDL_CreateWindowWithProperties(properties);
    SDL_DestroyProperties(properties);
    if (!window)
        log_line("SDL cannot use the game's window: %s", SDL_GetError());
    known = handle;
    return window;
}

void window_test_title(void)
{
    PostMessageA(display_window(), WM_NCLBUTTONDBLCLK, HTCAPTION, 0);
}

void window_test_mouse(UINT message, WPARAM wide)
{
    PostMessageA(display_window(), message, wide, 0);
}
