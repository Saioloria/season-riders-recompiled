#include <SDL3/SDL.h>
#include <string.h>
#include <windows.h>

#include "display.h"
#include "hidden.h"
#include "log.h"
#include "mouse.h"
#include "native32.h"
#include "options.h"
#include "pointer.h"
#include "shim.h"
#include "window.h"

#define WINDOW ((HWND)(uintptr_t)0x10001)
#define DESKTOP 0x10000u
#define ICON 0x20001u
#define QUEUE 512
#define TEST_EVENTS 16
#define WAIT 5
#define LAST_PICTURES 4
#define FILE_ICON 1
#define TITLE_SIZE 256

typedef struct {
    UINT message;
    WPARAM wide;
    LPARAM value;
    DWORD time;
} message_t;

typedef struct {
    uint32_t size, style, procedure, class_extra, window_extra, instance, icon, cursor, brush, menu, name, small_icon;
} class_t;

typedef struct {
    uint32_t window, message, wide, value, time;
    int32_t x, y;
} guest_message_t;

static SDL_Window *window;
static SDL_Surface *icon;
static uint32_t game_procedure;
static WNDPROC procedure;
static DWORD style;
static message_t queue[QUEUE];
static int first, count;
static bool quitting, closing;
static int quit_code;
static SDL_Mutex *lock;
static SDL_Event test_events[TEST_EVENTS];
static int test_count;
static volatile bool test_behind;

static LRESULT CALLBACK game(HWND handle, UINT message, WPARAM wide, LPARAM value)
{
    if (!game_procedure)
        return 0;
    const uint32_t arguments[4] = {(uint32_t)(uintptr_t)handle, message, (uint32_t)wide, (uint32_t)value};
    mach_enter();
    native32_call_guest(game_procedure, 4, arguments);
    LRESULT result = (int32_t)g_eax;
    mach_leave();
    return result;
}

SDL_Window *window_of(HWND handle)
{
    static bool prepared;
    if (handle != WINDOW || !window)
        return NULL;
    if (!prepared)
        mouse_prepare(handle);
    prepared = true;
    return window;
}

LRESULT WINAPI host_CallWindowProcA(WNDPROC called, HWND handle, UINT message, WPARAM wide, LPARAM value)
{
    return called(handle, message, wide, value);
}

LRESULT WINAPI host_SendMessageA(HWND handle, UINT message, WPARAM wide, LPARAM value)
{
    return handle == WINDOW && procedure ? procedure(handle, message, wide, value) : 0;
}

BOOL WINAPI host_PostMessageA(HWND handle, UINT message, WPARAM wide, LPARAM value)
{
    if (handle != WINDOW)
        return FALSE;
    SDL_LockMutex(lock);
    bool room = count < QUEUE;
    if (room)
        queue[(first + count++) % QUEUE] = (message_t){message, wide, value, (DWORD)SDL_GetTicks()};
    SDL_UnlockMutex(lock);
    return room;
}

static bool take(message_t *message, bool remove)
{
    SDL_LockMutex(lock);
    bool found = count > 0;
    if (found) {
        *message = queue[first];
        if (remove) {
            first = (first + 1) % QUEUE;
            count--;
        }
    }
    SDL_UnlockMutex(lock);
    if (!found && quitting) {
        *message = (message_t){WM_QUIT, (WPARAM)quit_code, 0, (DWORD)SDL_GetTicks()};
        return true;
    }
    return found;
}

static WPARAM key_of(SDL_Scancode code)
{
    static const struct {
        SDL_Scancode code;
        BYTE key;
    } known[] = {{SDL_SCANCODE_RETURN, VK_RETURN}, {SDL_SCANCODE_KP_ENTER, VK_RETURN}, {SDL_SCANCODE_ESCAPE, VK_ESCAPE}, {SDL_SCANCODE_BACKSPACE, VK_BACK}, {SDL_SCANCODE_TAB, VK_TAB},
                 {SDL_SCANCODE_SPACE, VK_SPACE}, {SDL_SCANCODE_LEFT, VK_LEFT}, {SDL_SCANCODE_RIGHT, VK_RIGHT}, {SDL_SCANCODE_UP, VK_UP}, {SDL_SCANCODE_DOWN, VK_DOWN}, {SDL_SCANCODE_HOME, VK_HOME},
                 {SDL_SCANCODE_END, VK_END}, {SDL_SCANCODE_PAGEUP, VK_PRIOR}, {SDL_SCANCODE_PAGEDOWN, VK_NEXT}, {SDL_SCANCODE_INSERT, VK_INSERT}, {SDL_SCANCODE_DELETE, VK_DELETE},
                 {SDL_SCANCODE_LSHIFT, VK_SHIFT}, {SDL_SCANCODE_RSHIFT, VK_SHIFT}, {SDL_SCANCODE_LCTRL, VK_CONTROL}, {SDL_SCANCODE_RCTRL, VK_CONTROL}, {SDL_SCANCODE_LALT, VK_MENU},
                 {SDL_SCANCODE_RALT, VK_MENU}, {SDL_SCANCODE_PAUSE, VK_PAUSE}, {SDL_SCANCODE_0, '0'}};
    if (code >= SDL_SCANCODE_A && code <= SDL_SCANCODE_Z) {
        SDL_Keycode letter = SDL_GetKeyFromScancode(code, SDL_KMOD_NONE, false);
        return letter >= 'a' && letter <= 'z' ? (WPARAM)(letter - 'a' + 'A') : (WPARAM)('A' + code - SDL_SCANCODE_A);
    }
    if (code >= SDL_SCANCODE_1 && code <= SDL_SCANCODE_9)
        return (WPARAM)('1' + code - SDL_SCANCODE_1);
    if (code >= SDL_SCANCODE_F1 && code <= SDL_SCANCODE_F12)
        return (WPARAM)(VK_F1 + code - SDL_SCANCODE_F1);
    for (size_t i = 0; i < SDL_arraysize(known); i++)
        if (known[i].code == code)
            return known[i].key;
    return 0;
}

static int letter_of(Uint32 letter)
{
    static const Uint16 special[32] = {0x20AC, 0, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0, 0x017D, 0,
                                       0, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0, 0x017E, 0x0178};
    if (letter < 0x80 || (letter >= 0xA0 && letter <= 0xFF))
        return (int)letter;
    for (int i = 0; i < 32; i++)
        if (special[i] && special[i] == letter)
            return 0x80 + i;
    return 0;
}

static void type(const char *text)
{
    for (Uint32 letter; (letter = SDL_StepUTF8(&text, NULL)) != 0;) {
        int found = letter_of(letter);
        if (found)
            host_PostMessageA(WINDOW, WM_CHAR, (WPARAM)found, 1);
    }
}

static void type_key(const SDL_KeyboardEvent *key)
{
    char text[5] = "";
    SDL_Keycode letter = SDL_GetKeyFromScancode(key->scancode, key->mod, false);
    if (letter < SDLK_SPACE || letter == SDLK_DELETE || letter > 0xFFFF || (key->mod & (SDL_KMOD_CTRL | SDL_KMOD_LALT | SDL_KMOD_GUI)))
        return;
    SDL_UCS4ToUTF8(letter, text);
    type(text);
}

static LPARAM pixels(int x, int y)
{
    return (LPARAM)((UINT)(x & 0xFFFF) | (UINT)(y & 0xFFFF) << 16);
}

static void close_window(void)
{
    if (!closing)
        host_PostMessageA(WINDOW, WM_CLOSE, 0, 0);
    closing = true;
}

static float density(void)
{
    float found = SDL_GetWindowPixelDensity(window);
    return found > 0.0f ? found : 1.0f;
}

static void pass_on(const SDL_Event *event)
{
    static const UINT buttons[4][2] = {{0, 0}, {WM_LBUTTONUP, WM_LBUTTONDOWN}, {WM_MBUTTONUP, WM_MBUTTONDOWN}, {WM_RBUTTONUP, WM_RBUTTONDOWN}};
    switch (event->type) {
    case SDL_EVENT_QUIT:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        close_window();
        break;
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        host_PostMessageA(WINDOW, WM_SIZE, SIZE_RESTORED, pixels(event->window.data1, event->window.data2));
        break;
    case SDL_EVENT_WINDOW_MINIMIZED:
        host_PostMessageA(WINDOW, WM_SIZE, SIZE_MINIMIZED, 0);
        break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        host_PostMessageA(WINDOW, WM_SETFOCUS, 0, 0);
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        host_PostMessageA(WINDOW, WM_KILLFOCUS, 0, 0);
        break;
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        if (!options.simulated && key_of(event->key.scancode))
            host_PostMessageA(WINDOW, (event->key.mod & SDL_KMOD_ALT ? WM_SYSKEYDOWN : WM_KEYDOWN) + (event->key.down ? 0 : 1), key_of(event->key.scancode), event->key.down ? 1 : (LPARAM)0xC0000001);
        if (!options.simulated && event->key.down && !SDL_TextInputActive(window))
            type_key(&event->key);
        break;
    case SDL_EVENT_TEXT_INPUT:
        if (!options.simulated)
            type(event->text.text);
        break;
    case SDL_EVENT_MOUSE_MOTION:
        host_PostMessageA(WINDOW, WM_MOUSEMOVE, 0, pixels((int)(event->motion.x * density()), (int)(event->motion.y * density())));
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (options.original && event->button.button <= SDL_BUTTON_RIGHT)
            host_PostMessageA(WINDOW, buttons[event->button.button][event->button.down], 0, pixels((int)(event->button.x * density()), (int)(event->button.y * density())));
        break;
    default:
        break;
    }
}

static void pump(void)
{
    SDL_Event event;
    SDL_LockMutex(lock);
    for (int i = 0; i < test_count; i++)
        SDL_PushEvent(&test_events[i]);
    test_count = 0;
    SDL_UnlockMutex(lock);
    SDL_PumpEvents();
    while (SDL_PeepEvents(&event, 1, SDL_GETEVENT, SDL_EVENT_FIRST, SDL_EVENT_LAST) > 0)
        pass_on(&event);
}

static bool is_full(void)
{
    return (style & WS_POPUP) != 0;
}

static void place(int x, int y, int width, int height)
{
    if (is_full() && hidden_window()) {
        SDL_SetWindowSize(window, (int)((float)width / density()), (int)((float)height / density()));
    } else if (is_full()) {
        SDL_SetWindowFullscreen(window, true);
    } else {
        SDL_SetWindowFullscreen(window, false);
        SDL_SyncWindow(window);
        if (SDL_GetWindowFlags(window) & SDL_WINDOW_MAXIMIZED) {
            SDL_RestoreWindow(window);
            SDL_SyncWindow(window);
        }
        SDL_SetWindowSize(window, (int)((float)width / density()), (int)((float)height / density()));
        SDL_SetWindowPosition(window, (int)((float)x / density()), (int)((float)y / density()));
    }
    SDL_SyncWindow(window);
}

HWND WINAPI host_CreateWindowExA(DWORD extended, LPCSTR name, LPCSTR title, DWORD wanted, int x, int y, int width, int height, HWND parent, HMENU menu, HINSTANCE instance, LPVOID data)
{
    (void)extended;
    (void)name;
    (void)parent;
    (void)menu;
    (void)instance;
    (void)data;
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");
    if (window || !SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        log_line("no window: %s", window ? "the game wants a second one" : SDL_GetError());
        return NULL;
    }
    style = wanted;
    lock = SDL_CreateMutex();
    window = SDL_CreateWindow(title, width, height, SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!window) {
        log_line("no window: %s", SDL_GetError());
        return NULL;
    }
    if (icon)
        SDL_SetWindowIcon(window, icon);
    place(x, y, width, height);
    procedure = game;
    host_SendMessageA(WINDOW, WM_CREATE, 0, 0);
    return WINDOW;
}

BOOL WINAPI host_GetClientRect(HWND handle, RECT *area)
{
    int width = 0, height = 0;
    bool ok = handle == WINDOW && SDL_GetWindowSizeInPixels(window, &width, &height);
    *area = (RECT){0, 0, width, height};
    return ok;
}

BOOL WINAPI host_GetWindowRect(HWND handle, RECT *area)
{
    int x = 0, y = 0;
    bool ok = host_GetClientRect(handle, area) && SDL_GetWindowPosition(window, &x, &y);
    x = (int)((float)x * density());
    y = (int)((float)y * density());
    *area = (RECT){x, y, x + area->right, y + area->bottom};
    return ok;
}

BOOL WINAPI host_SetWindowPos(HWND handle, HWND after, int x, int y, int width, int height, UINT flags)
{
    (void)after;
    (void)flags;
    if (handle == WINDOW)
        place(x, y, width, height);
    return handle == WINDOW;
}

BOOL WINAPI host_AdjustWindowRect(RECT *area, DWORD wanted, BOOL menu)
{
    (void)area;
    (void)wanted;
    (void)menu;
    return TRUE;
}

BOOL WINAPI host_IsIconic(HWND handle)
{
    return handle == WINDOW && (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED) != 0;
}

BOOL WINAPI host_IsZoomed(HWND handle)
{
    return handle == WINDOW && (SDL_GetWindowFlags(window) & SDL_WINDOW_MAXIMIZED) != 0;
}

BOOL WINAPI host_ShowWindow(HWND handle, int how)
{
    if (handle != WINDOW || how != SW_MAXIMIZE)
        return FALSE;
    SDL_MaximizeWindow(window);
    return SDL_SyncWindow(window);
}

HMONITOR WINAPI host_MonitorFromWindow(HWND handle, DWORD flags)
{
    (void)flags;
    return (HMONITOR)(uintptr_t)(handle == WINDOW ? SDL_GetDisplayForWindow(window) : SDL_GetPrimaryDisplay());
}

HMONITOR WINAPI host_MonitorFromPoint(POINT point, DWORD flags)
{
    (void)point;
    (void)flags;
    SDL_InitSubSystem(SDL_INIT_VIDEO);
    return (HMONITOR)(uintptr_t)SDL_GetPrimaryDisplay();
}

BOOL WINAPI host_GetMonitorInfoA(HMONITOR monitor, MONITORINFO *info)
{
    SDL_Rect bounds = {0};
    bool ok = SDL_GetDisplayBounds((SDL_DisplayID)(uintptr_t)monitor, &bounds);
    const SDL_DisplayMode *mode = SDL_GetDesktopDisplayMode((SDL_DisplayID)(uintptr_t)monitor);
    float dense = mode && mode->pixel_density > 0.0f ? mode->pixel_density : 1.0f;
    LONG x = (LONG)((float)bounds.x * dense), y = (LONG)((float)bounds.y * dense);
    info->rcMonitor = info->rcWork = (RECT){x, y, x + (LONG)((float)bounds.w * dense + 0.5f), y + (LONG)((float)bounds.h * dense + 0.5f)};
    return ok;
}

LONG_PTR WINAPI host_SetWindowLongPtrA(HWND handle, int index, LONG_PTR value)
{
    LONG_PTR before = 0;
    if (handle == WINDOW && index == GWLP_WNDPROC) {
        before = (LONG_PTR)procedure;
        procedure = (WNDPROC)value;
    } else if (handle == WINDOW && index == GWL_STYLE) {
        before = (LONG_PTR)style;
        style = (DWORD)value;
    }
    return before;
}

static bool has_focus(void)
{
    static int pictures_left;
    bool front = options.simulated ? !test_behind : (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS) != 0;
    if (!window || closing)
        return false;
    if (front) {
        pictures_left = options.original ? 0 : LAST_PICTURES;
        return true;
    }
    if (pictures_left == 1)
        log_line("window: another one is in front, the game waits");
    return pictures_left > 0 && pictures_left--;
}

static LRESULT usual_answer(UINT message)
{
    if (message == WM_CLOSE) {
        SDL_HideWindow(window);
        host_SendMessageA(WINDOW, WM_DESTROY, 0, 0);
    }
    return message == WM_ERASEBKGND;
}

static SDL_Surface *read_icon(const uint8_t *data, size_t size)
{
    int entries = size > 6 ? data[4] | data[5] << 8 : 0, best = -1, widest = 0;
    for (int i = 0; i < entries && 6 + 16 * (size_t)(i + 1) <= size; i++) {
        int width = data[6 + i * 16] ? data[6 + i * 16] : 256, bits = data[6 + i * 16 + 6];
        if (width * 64 + bits > widest) {
            widest = width * 64 + bits;
            best = i;
        }
    }
    if (best < 0)
        return NULL;
    uint32_t length, offset;
    memcpy(&length, data + 6 + best * 16 + 8, 4);
    memcpy(&offset, data + 6 + best * 16 + 12, 4);
    if ((uint64_t)offset + length > size || length < 40)
        return NULL;
    if (!memcmp(data + offset, "\x89PNG", 4))
        return SDL_LoadPNG_IO(SDL_IOFromConstMem(data + offset, length), true);
    BITMAPINFOHEADER info;
    memcpy(&info, data + offset, sizeof info);
    int width = info.biWidth, height = info.biHeight / 2, bits = info.biBitCount;
    if (width < 1 || height < 1 || width > 256 || height > 256 || (bits != 4 && bits != 8 && bits != 24 && bits != 32))
        return NULL;
    uint32_t colors = bits > 8 ? 0 : info.biClrUsed ? info.biClrUsed : 1u << bits, pitch = (uint32_t)(width * bits + 31) / 32 * 4, mask_pitch = (uint32_t)(width + 31) / 32 * 4;
    const uint8_t *palette = data + offset + info.biSize, *picture = palette + colors * 4, *mask = picture + pitch * (uint32_t)height;
    if ((uint64_t)(mask - data) + (uint64_t)mask_pitch * (uint32_t)height > size)
        return NULL;
    SDL_Surface *made = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_ARGB8888);
    for (int y = 0; made && y < height; y++) {
        const uint8_t *row = picture + pitch * (uint32_t)(height - 1 - y), *hidden = mask + mask_pitch * (uint32_t)(height - 1 - y);
        for (int x = 0; x < width; x++) {
            const uint8_t *color = bits == 32 ? row + x * 4 : bits == 24 ? row + x * 3 : palette + 4 * (bits == 8 ? row[x] : x % 2 ? row[x / 2] & 15 : row[x / 2] >> 4);
            uint8_t alpha = bits == 32 ? color[3] : hidden[x / 8] >> (7 - x % 8) & 1 ? 0 : 255;
            SDL_WriteSurfacePixel(made, x, y, color[2], color[1], color[0], alpha);
        }
    }
    return made;
}

#undef CreateWindowExA
#undef GetClientRect
#undef GetWindowRect
#undef IsIconic
#undef IsZoomed
#undef ShowWindow
#undef PostMessageA

void window_test_behind(bool behind)
{
    test_behind = behind;
}

void window_test_title(void)
{
#ifdef _WIN32
    PostMessageA(SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL), WM_NCLBUTTONDBLCLK, HTCAPTION, 0);
#else
    if (SDL_GetWindowFlags(window) & SDL_WINDOW_MAXIMIZED)
        SDL_RestoreWindow(window);
    else
        SDL_MaximizeWindow(window);
#endif
}

void window_test_mouse(UINT message, WPARAM wide)
{
#ifdef _WIN32
    PostMessageA(SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL), message, wide, 0);
#else
    SDL_Event event = {.type = message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP};
    event.button.button = message == WM_LBUTTONDOWN || message == WM_LBUTTONUP ? SDL_BUTTON_LEFT : SDL_BUTTON_RIGHT;
    event.button.down = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
    if (message == WM_MOUSEWHEEL) {
        event = (SDL_Event){.type = SDL_EVENT_MOUSE_WHEEL};
        event.wheel.y = (float)(SHORT)HIWORD(wide) / WHEEL_DELTA;
        event.wheel.integer_y = (Sint32)event.wheel.y;
    }
    SDL_LockMutex(lock);
    if (test_count < TEST_EVENTS)
        test_events[test_count++] = event;
    SDL_UnlockMutex(lock);
#endif
}

FUNCTION(LoadImageA, 6)
{
    char path[MAX_PATH];
    size_t size = 0;
    uint8_t *data = A32(2) == FILE_ICON && A32(1) > 0xFFFF && hle_host_path(ASTR(1), path, sizeof path) ? SDL_LoadFile(path, &size) : NULL;
    if (data && !icon)
        icon = read_icon(data, size);
    SDL_free(data);
    RETURN(icon ? ICON : 0);
}

FUNCTION(RegisterClassExA, 1)
{
    const class_t *description = APTR(0);
    game_procedure = description->procedure;
    RETURN(1);
}

FUNCTION(CreateWindowExA, 12)
{
    char title[TITLE_SIZE];
    SDL_strlcpy(title, A32(2) ? ASTR(2) : "", sizeof title);
    RETURN((uintptr_t)display_create_window(A32(0), "", title, A32(3), (int)A32(4), (int)A32(5), (int)A32(6), (int)A32(7), NULL, NULL, NULL, NULL));
}

FUNCTION(ShowWindow, 2)
{
    if (window && A32(1)) {
        if (!hidden_window())
            SDL_ShowWindow(window);
        SDL_SyncWindow(window);
        if (options.seconds)
            host_PostMessageA(WINDOW, WM_SETFOCUS, 0, 0);
    }
    RETURN(0);
}

FUNCTION(UpdateWindow, 1)
{
    RETURN(1);
}

FUNCTION(SetFocus, 1)
{
    RETURN(0);
}

FUNCTION(GetFocus, 0)
{
    RETURN(has_focus() ? (uintptr_t)WINDOW : 0);
}

FUNCTION(IsIconic, 1)
{
    RETURN(host_IsIconic(WINDOW));
}

FUNCTION(GetDesktopWindow, 0)
{
    RETURN(DESKTOP);
}

FUNCTION(FindWindowA, 2)
{
    RETURN(0);
}

FUNCTION(GetSystemMetrics, 1)
{
    SDL_InitSubSystem(SDL_INIT_VIDEO);
    const SDL_DisplayMode *mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
    float size = !mode ? 0.0f : A32(0) == SM_CXSCREEN ? (float)mode->w : A32(0) == SM_CYSCREEN ? (float)mode->h : 0.0f;
    RETURN((uint32_t)(size * (mode && mode->pixel_density > 0.0f ? mode->pixel_density : 1.0f) + 0.5f));
}

FUNCTION(GetClientRect, 2)
{
    RECT area;
    BOOL ok = display_client_area((HWND)(uintptr_t)A32(0), &area);
    memcpy(APTR(1), &area, sizeof area);
    RETURN(ok);
}

FUNCTION(GetWindowRect, 2)
{
    RECT area;
    BOOL ok = host_GetWindowRect((HWND)(uintptr_t)A32(0), &area);
    memcpy(APTR(1), &area, sizeof area);
    RETURN(ok);
}

FUNCTION(PostMessageA, 4)
{
    RETURN(host_PostMessageA((HWND)(uintptr_t)A32(0), A32(1), A32(2), (int32_t)A32(3)));
}

static void write_message(uint32_t place, const message_t *message)
{
    guest_message_t *out = guest_pointer(place);
    *out = (guest_message_t){(uint32_t)(uintptr_t)WINDOW, message->message, (uint32_t)message->wide, (uint32_t)message->value, message->time, 0, 0};
}

FUNCTION(PeekMessageA, 5)
{
    message_t message;
    pump();
    bool found = take(&message, (A32(4) & PM_REMOVE) != 0);
    if (found)
        write_message(A32(0), &message);
    RETURN(found);
}

FUNCTION(GetMessageA, 4)
{
    message_t message;
    for (pump(); !take(&message, true); pump()) {
        int depth = mach_release();
        SDL_WaitEventTimeout(NULL, WAIT);
        mach_reacquire(depth);
    }
    write_message(A32(0), &message);
    RETURN(message.message != WM_QUIT);
}

FUNCTION(TranslateMessage, 1)
{
    const guest_message_t *message = APTR(0);
    bool control = message->wide == VK_BACK || message->wide == VK_TAB || message->wide == VK_RETURN || message->wide == VK_ESCAPE;
    if (message->message == WM_KEYDOWN && (control || (options.seconds && (message->wide == VK_SPACE || (message->wide >= '0' && message->wide <= 'Z')))))
        host_PostMessageA(WINDOW, WM_CHAR, message->wide >= 'A' ? message->wide - 'A' + 'a' : message->wide, 1);
    RETURN(0);
}

FUNCTION(DispatchMessageA, 1)
{
    const guest_message_t *message = APTR(0);
    RETURN(host_SendMessageA(WINDOW, message->message, message->wide, (int32_t)message->value));
}

FUNCTION(DefWindowProcA, 4)
{
    RETURN(usual_answer(A32(1)));
}

FUNCTION(PostQuitMessage, 1)
{
    quitting = true;
    quit_code = (int)A32(0);
    RETURN(0);
}

FUNCTION(SetCursor, 1)
{
    RETURN(0);
}

FUNCTION(GetCursorPos, 1)
{
    POINT point;
    BOOL ok = pointer_get(&point);
    memcpy(APTR(0), &point, sizeof point);
    RETURN(ok);
}

FUNCTION(SetCursorPos, 2)
{
    RETURN(pointer_set((int)A32(0), (int)A32(1)));
}

FUNCTION(MessageBeep, 1)
{
    RETURN(1);
}

FUNCTION(MessageBoxA, 4)
{
    const char *text = A32(1) ? ASTR(1) : "", *title = A32(2) ? ASTR(2) : "";
    log_line("message box \"%s\": %s", title, text);
    if (options.seconds)
        RETURN(IDCANCEL);
    char *shown = SDL_iconv_string("UTF-8", "ISO-8859-1", text, SDL_strlen(text) + 1);
    int depth = mach_release();
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Season Riders Recompiled", shown ? shown : "", window);
    mach_reacquire(depth);
    SDL_free(shown);
    RETURN(IDOK);
}

FUNCTION(ShellExecuteA, 6)
{
    const char *file = A32(2) ? ASTR(2) : "";
    log_line("shell %s", file);
    if (!options.seconds && (!SDL_strncasecmp(file, "http://", 7) || !SDL_strncasecmp(file, "https://", 8)))
        SDL_OpenURL(file);
    RETURN(33);
}

FUNCTION(GetOpenFileNameA, 1)
{
    RETURN(0);
}

FUNCTION(GetSaveFileNameA, 1)
{
    RETURN(0);
}

FUNCTION(CoInitialize, 1)
{
    RETURN(0);
}

FUNCTION(timeGetTime, 0)
{
    RETURN(hle_ticks_ms());
}

void window_register(void)
{
    static const win32hle_shim functions[] = {
        ENTRY(LoadImageA), ENTRY(RegisterClassExA), ENTRY(CreateWindowExA), ENTRY(ShowWindow), ENTRY(UpdateWindow), ENTRY(SetFocus), ENTRY(GetFocus), ENTRY(IsIconic), ENTRY(GetDesktopWindow),
        ENTRY(FindWindowA), ENTRY(GetSystemMetrics), ENTRY(GetClientRect), ENTRY(GetWindowRect), ENTRY(PostMessageA), ENTRY(PeekMessageA), ENTRY(GetMessageA), ENTRY(TranslateMessage),
        ENTRY(DispatchMessageA), ENTRY(DefWindowProcA), ENTRY(PostQuitMessage), ENTRY(SetCursor), ENTRY(GetCursorPos), ENTRY(SetCursorPos), ENTRY(MessageBeep), ENTRY(MessageBoxA),
        ENTRY(ShellExecuteA), ENTRY(GetOpenFileNameA), ENTRY(GetSaveFileNameA), ENTRY(CoInitialize), ENTRY(timeGetTime), {0}};
    win32hle_register(functions);
}
