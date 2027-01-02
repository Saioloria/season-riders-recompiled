#include "mouse.h"

#include "device.h"
#include "display.h"
#include "film.h"
#include "gamepad.h"
#include "log.h"
#include "mac.h"
#include "options.h"
#include "start.h"

#define OUR_MESSAGE (WM_APP + 0x51)
#define POINTS_OF_WHEEL 10.0f
#define POINTS_OF_LINE 30
#define SETTLED 1000

static HWND game_window;
static WNDPROC game_procedure;
static SDL_Window *sdl_window;
static volatile LONG swiped_x, swiped_y, scrolled;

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
    if (message == OUR_MESSAGE && value == WM_LBUTTONDOWN && start_end_logos())
        return 0;
    if (message == OUR_MESSAGE)
        return CallWindowProcA(game_procedure, window, (UINT)value, wide, 0);
    if (sdl_window && is_from_windows(message))
        return 0;
    return CallWindowProcA(game_procedure, window, message, wide, message == WM_SIZE ? display_scaled(value) : value);
}

static bool by_program;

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

static void swipe(float x, float y, float lines, bool glides)
{
    InterlockedExchangeAdd(&scrolled, (LONG)lines);
    if (glides)
        return;
    InterlockedExchangeAdd(&swiped_x, (LONG)x);
    InterlockedExchangeAdd(&swiped_y, (LONG)y);
}

static bool is_swipe(const SDL_MouseWheelEvent *wheel)
{
    bool glides;
    if (!mac_is_swipe(&glides))
        return false;
    float side = wheel->direction == SDL_MOUSEWHEEL_FLIPPED ? -POINTS_OF_WHEEL : POINTS_OF_WHEEL;
    swipe(wheel->x * side, wheel->y * side, wheel->y * POINTS_OF_WHEEL, glides);
    return true;
}

static void turn_wheel(int steps)
{
    SendMessageA(game_window, OUR_MESSAGE, MAKEWPARAM(0, (WORD)(SHORT)(steps * WHEEL_DELTA)), WM_MOUSEWHEEL);
}

#ifdef _WIN32
static bool SDLCALL find_source(void *unused, MSG *message)
{
    static bool told;
    INPUT_MESSAGE_SOURCE source = {0};
    (void)unused;
    if (message->message < WM_MOUSEFIRST || message->message > WM_MOUSELAST)
        return true;
    by_program = GetCurrentInputMessageSource(&source) && source.originId == IMO_INJECTED;
    if (by_program && !told)
        log_line("mouse: another program moves it, such as Steam for a controller");
    told |= by_program;
    return true;
}
#endif

bool mouse_is_moved_by_program(void)
{
    return by_program;
}

static bool SDLCALL pass_on(void *unused, SDL_Event *event)
{
    static bool away;
    (void)unused;
    UINT message = 0;
    if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN || event->type == SDL_EVENT_MOUSE_BUTTON_UP) {
        message = device_drops_click((uint32_t)film_ticks(), event->button.button, event->button.down, by_program) ? 0 : message_of(event->button.button, event->button.down);
    } else if (event->type == SDL_EVENT_WINDOW_FOCUS_LOST) {
        away = true;
        gamepad_haptics(true);
    } else if (event->type == SDL_EVENT_WINDOW_FOCUS_GAINED && away) {
        away = false;
        device_returned((uint32_t)film_ticks());
    } else if (event->type == SDL_EVENT_MOUSE_WHEEL && !is_swipe(&event->wheel) && event->wheel.integer_y) {
        turn_wheel(event->wheel.integer_y);
    }
    if (message)
        SendMessageA(game_window, OUR_MESSAGE, 0, message);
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
#ifdef _WIN32
    SDL_SetWindowsMessageHook(find_source, NULL);
#endif
}

void mouse_keep(bool inside)
{
    static SDL_Rect kept;
    SDL_Rect area = {0};
    if (!sdl_window || (inside && !SDL_GetWindowSize(sdl_window, &area.w, &area.h)) || SDL_RectsEqual(&area, &kept))
        return;
    kept = area;
    if (options.seconds)
        log_line("pointer: %s", inside ? "stays in the window" : "goes where it wants");
    if (!options.simulated && !SDL_SetWindowMouseRect(sdl_window, inside ? &area : NULL))
        log_line("the pointer cannot be kept: %s", SDL_GetError());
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

static bool on_our_screen(void)
{
    SDL_Rect screen;
    float x, y;
    SDL_GetGlobalMouseState(&x, &y);
    return SDL_GetDisplayBounds(SDL_GetDisplayForWindow(sdl_window), &screen) && x >= (float)screen.x && x < (float)(screen.x + screen.w) && y >= (float)screen.y && y < (float)(screen.y + screen.h);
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
    bool on_picture = display_to_picture(x, y, width, height, scale_of_picture(), client);
    if (!on_picture && on_our_screen())
        *inside = display_keep_in_picture(client);
    else
        *inside = on_picture && SDL_GetMouseFocus() == sdl_window;
    return true;
}

void mouse_warp(POINT client)
{
    if (!sdl_window)
        return;
    float x, y;
    int width = 0, height = 0;
    SDL_GetWindowSize(sdl_window, &width, &height);
    display_to_window(client, width, height, scale_of_picture(), &x, &y);
    SDL_WarpMouseInWindow(sdl_window, x, y);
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

void mouse_swiped(bool scrolls, float *x, float *y)
{
    LONG lines = scrolls ? scrolled / POINTS_OF_LINE : 0;
    *x = (float)InterlockedExchange(&swiped_x, 0);
    *y = (float)InterlockedExchange(&swiped_y, 0);
    if (!scrolls)
        InterlockedExchange(&scrolled, 0);
    if (!lines)
        return;
    InterlockedExchangeAdd(&scrolled, -lines * POINTS_OF_LINE);
    turn_wheel((int)lines);
}

void mouse_test_swipe(int x, int y)
{
    swipe((float)x, (float)y, (float)-y, false);
}

void mouse_hide(bool hidden)
{
    static bool now;
    static Uint64 since;
    if (hidden != now)
        since = SDL_GetTicks();
    now = hidden;
    mac_hide_pointer(hidden);
    if (!since || SDL_GetTicks() - since < SETTLED)
        return;
    since = 0;
#ifdef __APPLE__
    log_line("pointer of the system: %s, on the screen %d", hidden ? "hidden" : "free", mac_shows_pointer());
#endif
}

SDL_MouseButtonFlags mouse_buttons(void)
{
    return sdl_window ? SDL_GetGlobalMouseState(NULL, NULL) : 0;
}
