#include "display.h"

#include <math.h>
#include <stdlib.h>

#include "controls.h"
#include "direct3d.h"
#include "engine_info.h"
#include "film.h"
#include "guest.h"
#include "log.h"
#include "mouse.h"
#include "native32.h"
#include "options.h"
#include "pointer.h"
#include "quality.h"
#include "settings.h"
#include "settings_menu.h"
#include "view.h"

#define ENGINE_WIDTH 0x2E0
#define ENGINE_HEIGHT 0x2E4
#define ENGINE_ASPECT 0x2F4
#define RENDERER_VIEW 0x54
#define RENDERER_ASPECT 0xAC
#define RENDERER_VIEWPORT 0xE4
#define RENDERER_FULL_VIEW 0x718
#define SMALLEST 64
#define ARRANGE 30
#define RIGHT_SIZE 500
#define OLD_WIDTH 800
#define OLD_HEIGHT 600
#define FREE_WIDTH 1280
#define FREE_HEIGHT 720

typedef struct {
    DWORD x, y, width, height;
    float near_z, far_z;
} viewport_t;

static HWND created;
static bool fullscreen, old_shape;
static RECT window_place;
static DWORD arranged;
static volatile LONG asked = -1, asked_width, asked_height;

static RECT monitor_area(HWND window)
{
    MONITORINFO info = {.cbSize = sizeof info};
    POINT corner = {0, 0};
    HMONITOR monitor = window ? MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST)
                              : MonitorFromPoint(corner, MONITOR_DEFAULTTOPRIMARY);
    GetMonitorInfoA(monitor, &info);
    return info.rcMonitor;
}

static RECT centered(HWND window, int width, int height)
{
    RECT monitor = monitor_area(window), place = {0, 0, width, height};
    AdjustWindowRect(&place, WS_OVERLAPPEDWINDOW, FALSE);
    int outer_width = place.right - place.left, outer_height = place.bottom - place.top;
    place.left = monitor.left + max(0, (monitor.right - monitor.left - outer_width) / 2);
    place.top = monitor.top + max(0, (monitor.bottom - monitor.top - outer_height) / 2);
    place.right = place.left + outer_width;
    place.bottom = place.top + outer_height;
    return place;
}

static float pixels_of_point(void)
{
    SDL_Window *shown = mouse_window();
    const SDL_DisplayMode *mode = SDL_GetDesktopDisplayMode(shown ? SDL_GetDisplayForWindow(shown) : SDL_GetPrimaryDisplay());
    return options.seconds || !mode ? 1.0f : max(mode->pixel_density, 1.0f);
}

static RECT usual_place(HWND window)
{
    int width = options.width ? options.width : FREE_WIDTH, height = options.width ? options.height : FREE_HEIGHT;
    float density = pixels_of_point();
    if (old_shape) {
        width = OLD_WIDTH;
        height = OLD_HEIGHT;
    }
    return centered(window, (int)((float)width * density + 0.5f), (int)((float)height * density + 0.5f));
}

static LONG scaled(LONG size, float scale)
{
    return max(SMALLEST, (LONG)((float)size * scale + 0.5f));
}

static float scale_of(LONG width, LONG height)
{
    return direct3d_can_resize() ? quality_scale(width, height) : 1.0f;
}

static void take_shape(LONG *width, LONG *height)
{
    int wide = *width, high = *height;
    if (options.original || !wide || !high)
        return;
    settings_shape(&wide, &high);
    *width = wide;
    *height = high;
}

void display_bars(int width, int height, RECT *picture)
{
    LONG wide = width, high = height;
    take_shape(&wide, &high);
    picture->left = (width - wide) / 2;
    picture->top = (height - high) / 2;
    picture->right = picture->left + wide;
    picture->bottom = picture->top + high;
}

bool display_to_picture(float x, float y, int width, int height, float scale, POINT *point)
{
    RECT picture;
    display_bars(width, height, &picture);
    point->x = (LONG)floorf((x - (float)picture.left) * scale);
    point->y = (LONG)floorf((y - (float)picture.top) * scale);
    return x >= (float)picture.left && y >= (float)picture.top && x < (float)picture.right && y < (float)picture.bottom;
}

bool display_keep_in_picture(POINT *point)
{
    RECT area = {0};
    if (!fullscreen || options.original)
        return false;
    display_area(&area);
    point->x = SDL_clamp(point->x, 0, area.right - 1);
    point->y = SDL_clamp(point->y, 0, area.bottom - 1);
    return true;
}

float display_text_factor(void)
{
    RECT area = {0};
    SDL_Window *shown = options.seconds ? NULL : mouse_window();
    GetClientRect(created, &area);
    return options.original ? 1.0f : settings_text_factor((float)area.bottom / max(shown ? SDL_GetWindowDisplayScale(shown) : 1.0f, 1.0f));
}

void display_to_window(POINT point, int width, int height, float scale, float *x, float *y)
{
    RECT picture;
    display_bars(width, height, &picture);
    *x = (float)picture.left + ceilf((float)point.x / scale);
    *y = (float)picture.top + ceilf((float)point.y / scale);
}

float display_wanted_scale(void)
{
    RECT area = {0};
    GetClientRect(created, &area);
    take_shape(&area.right, &area.bottom);
    return scale_of(area.right, area.bottom);
}

float display_scale(void)
{
    RECT area = {0};
    GetClientRect(created, &area);
    take_shape(&area.right, &area.bottom);
    float drawn = engine_info.screen_size ? (float)MEM32(engine_info.screen_size) : 0.0f;
    return area.right > 0 && drawn >= SMALLEST ? drawn / (float)area.right : 1.0f;
}

LPARAM display_scaled(LPARAM size)
{
    LONG width = LOWORD(size), height = HIWORD(size);
    take_shape(&width, &height);
    float scale = scale_of(width, height);
    if (width && height && scale != 1.0f)
        return MAKELPARAM(scaled(width, scale), scaled(height, scale));
    return MAKELPARAM(width, height);
}

BOOL WINAPI display_client_area(HWND window, RECT *area)
{
    if (!GetClientRect(window, area))
        return FALSE;
    if (window == created)
        take_shape(&area->right, &area->bottom);
    float scale = scale_of(area->right, area->bottom);
    if (window == created && scale != 1.0f && area->right && area->bottom) {
        area->right = scaled(area->right, scale);
        area->bottom = scaled(area->bottom, scale);
    }
    return TRUE;
}

void display_area(RECT *area)
{
    LONG width = engine_info.screen_size ? (LONG)MEM32(engine_info.screen_size) : 0, height = engine_info.screen_size ? (LONG)MEM32(engine_info.screen_size + 4) : 0;
    if (width < SMALLEST || height < SMALLEST)
        display_client_area(created, area);
    else
        *area = (RECT){0, 0, width, height};
}

HWND WINAPI display_create_window(DWORD extended, LPCSTR name, LPCSTR title, DWORD style, int x, int y, int width,
                                  int height, HWND parent, HMENU menu, HINSTANCE instance, LPVOID data)
{
    bool ours = style == WS_OVERLAPPEDWINDOW;
    if (ours && !options.original) {
        old_shape = settings.old_shape;
        window_place = options.width || old_shape || pixels_of_point() > 1.0f ? usual_place(NULL) : (RECT){x, y, x + width, y + height};
        fullscreen = !options.windowed && settings.fullscreen;
        RECT place = fullscreen ? monitor_area(NULL) : window_place;
        if (fullscreen)
            style = WS_POPUP;
        x = place.left;
        y = place.top;
        width = place.right - place.left;
        height = place.bottom - place.top;
        log_line("window: %s, %d x %d at %d %d", fullscreen ? "fullscreen" : "window", width, height, x, y);
    }
    HWND window = CreateWindowExA(extended, name, title, style, x, y, width, height, parent, menu, instance, data);
    if (ours || (options.original && !parent && !created))
        created = window;
    if (ours && !options.original && !fullscreen && settings.maximized)
        ShowWindow(window, SW_MAXIMIZE);
    return window;
}

HWND display_window(void)
{
    return created;
}

bool display_is_fullscreen(void)
{
    return fullscreen;
}

void display_ask(bool wanted)
{
    InterlockedExchange(&asked, wanted);
}

void display_ask_size(int width, int height)
{
    InterlockedExchange(&asked_height, height);
    InterlockedExchange(&asked_width, width);
}

static void place_window(HWND window, DWORD style, RECT place)
{
    SetWindowLongPtrA(window, GWL_STYLE, (LONG_PTR)(style | WS_VISIBLE));
    SetWindowPos(window, NULL, place.left, place.top, place.right - place.left, place.bottom - place.top,
                 SWP_NOZORDER | SWP_FRAMECHANGED | SWP_NOACTIVATE);
}

void display_picture_changed(void)
{
    RECT area = {0};
    HWND window = pointer_window();
    if (!window || !direct3d_can_resize())
        return;
    GetClientRect(window, &area);
    PostMessageA(window, WM_SIZE, SIZE_RESTORED, MAKELPARAM(area.right, area.bottom));
}

static void change_mode(HWND window, bool wanted)
{
    bool other = settings.old_shape != old_shape, zoomed = IsZoomed(window);
    if (wanted == fullscreen && !other)
        return;
    if (!fullscreen && !zoomed)
        GetWindowRect(window, &window_place);
    if (other) {
        old_shape = settings.old_shape;
        window_place = usual_place(window);
    }
    if (wanted == fullscreen && (wanted || zoomed)) {
        display_picture_changed();
        return;
    }
    fullscreen = wanted;
    place_window(window, wanted ? WS_POPUP : WS_OVERLAPPEDWINDOW, wanted ? monitor_area(window) : window_place);
    if (!wanted && settings.maximized)
        ShowWindow(window, SW_MAXIMIZE);
}

static void watch_maximized(HWND window)
{
    static bool was;
    if (fullscreen || IsIconic(window))
        return;
    bool now = IsZoomed(window);
    if (now != was && now != settings.maximized) {
        settings.maximized = now;
        controls_save();
        log_line("window: %s", now ? "maximized" : "no longer maximized");
    }
    was = now;
}

void display_follow_settings(void)
{
    HWND window = pointer_window();
    if (window && direct3d_can_resize())
        change_mode(window, settings.fullscreen);
}

static void tell_engine(DWORD width, DWORD height)
{
    uint32_t engine = MEM32(engine_info.engine_object), renderer = MEM32(engine_info.renderer);
    const viewport_t view = {0, 0, width, height, 0.0f, 1.0f};
    float aspect = (float)width / (float)height;
    MEM32(engine + ENGINE_WIDTH) = width;
    MEM32(engine + ENGINE_HEIGHT) = height;
    *(float *)guest_pointer(engine + ENGINE_ASPECT) = aspect;
    *(float *)guest_pointer(renderer + RENDERER_ASPECT) = aspect;
    *(viewport_t *)guest_pointer(renderer + RENDERER_VIEW) = view;
    *(viewport_t *)guest_pointer(renderer + RENDERER_VIEWPORT) = view;
    *(viewport_t *)guest_pointer(renderer + RENDERER_FULL_VIEW) = view;
    if (engine_info.pointer_area)
        *(RECT *)guest_pointer(engine_info.pointer_area) = (RECT){0, 0, (LONG)width, (LONG)height};
    view_enlarge(display_text_factor());
    view_fit_windows(engine, (float)width, (float)height);
    pointer_forget();
    log_line("window: the game draws %lu x %lu", width, height);
}

static void ask_for_right_size(DWORD width, DWORD height)
{
    static DWORD last;
    RECT area = {0};
    display_client_area(created, &area);
    bool right = labs((long)width - area.right) < 2 && labs((long)height - area.bottom) < 2;
    if (!area.right || IsIconic(created) || right || film_ticks() - last < RIGHT_SIZE)
        return;
    last = film_ticks();
    log_line("window: the game draws %lu x %lu instead of %ld x %ld", width, height, area.right, area.bottom);
    display_picture_changed();
}

static void follow_size(void)
{
    if (!engine_info.renderer || !MEM32(engine_info.renderer) || !MEM32(engine_info.engine_object))
        return;
    DWORD width = MEM32(engine_info.screen_size), height = MEM32(engine_info.screen_size + 4);
    uint32_t engine = MEM32(engine_info.engine_object);
    if (width < SMALLEST || height < SMALLEST)
        return;
    ask_for_right_size(width, height);
    bool changed = MEM32(engine + ENGINE_WIDTH) != width || MEM32(engine + ENGINE_HEIGHT) != height;
    if (!changed && film_ticks() - arranged < ARRANGE)
        return;
    arranged = film_ticks();
    if (changed) {
        settings_menu_wake();
        tell_engine(width, height);
    }
    view_enlarge(display_text_factor());
    view_arrange(engine, (float)width, (float)height);
    if (changed)
        settings_menu_rest();
}

void display_update(bool toggle_key)
{
    static bool was_down;
    HWND window = pointer_window();
    if (options.original || !window || !direct3d_can_resize())
        return;
    if (toggle_key && !was_down) {
        display_ask(!fullscreen);
        settings.fullscreen = !fullscreen;
        controls_save();
    }
    was_down = toggle_key;
    LONG wanted = InterlockedExchange(&asked, -1);
    LONG width = InterlockedExchange(&asked_width, 0);
    if (wanted >= 0)
        change_mode(window, wanted != 0);
    if (width && !fullscreen)
        place_window(window, WS_OVERLAPPEDWINDOW, centered(window, width, asked_height));
    watch_maximized(window);
    follow_size();
}
