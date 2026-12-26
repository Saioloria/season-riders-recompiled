#include "pointer.h"

#include "device.h"
#include "engine_info.h"
#include "log.h"
#include "options.h"
#include "pad_state.h"
#include "recomp_types.h"
#include "settings.h"

#define CAMERA_TIMEOUT 200
#define PAUSE 250
#define EDGE 48

static HWND game_window;
static POINT last_seen, anchor;
static bool seen, turning, camera_held, asked_alone;
static DWORD camera_asked;
static POINT aim;
static bool aiming;
static unsigned warps, background_warps;
static volatile LONG test_x, test_y, test_focused = 1, test_trembles;

void pointer_use_window(HWND window)
{
    game_window = window;
}

bool pointer_focused(void)
{
    if (options.seconds)
        return test_focused != 0;
    return game_window && GetForegroundWindow() == game_window;
}

static bool read_cursor(POINT *client, bool *inside)
{
    RECT area;
    if (options.seconds) {
        static LONG side;
        side = test_trembles ? !side : 0;
        client->x = test_x + side;
        client->y = test_y;
        GetClientRect(game_window, &area);
        *inside = PtInRect(&area, *client) != 0;
        return true;
    }
    POINT screen;
    if (!GetCursorPos(&screen))
        return false;
    *inside = WindowFromPoint(screen) == game_window && GetClientRect(game_window, &area);
    *client = screen;
    ScreenToClient(game_window, client);
    *inside = *inside && PtInRect(&area, *client);
    return true;
}

static void warp(POINT client)
{
    warps++;
    background_warps += !pointer_focused();
    if (options.seconds) {
        InterlockedExchange(&test_x, client.x);
        InterlockedExchange(&test_y, client.y);
        return;
    }
    ClientToScreen(game_window, &client);
    SetCursorPos(client.x, client.y);
}

void pointer_aim(float x, float y)
{
    aim.x = (LONG)x;
    aim.y = (LONG)y;
    aiming = true;
}

HWND pointer_window(void)
{
    return game_window;
}

void pointer_camera(bool held)
{
    camera_held = held;
    camera_asked = GetTickCount();
}

void pointer_check_buttons(void)
{
    static const UINT released[2] = {WM_LBUTTONUP, WM_RBUTTONUP};
    static bool down[2];
    static DWORD last_frame;
    bool paused = GetTickCount() - last_frame > PAUSE;
    bool swapped = GetSystemMetrics(SM_SWAPBUTTON) != 0;
    POINT cursor;
    bool inside = true;
    last_frame = GetTickCount();
    if (options.seconds || !game_window)
        return;
    read_cursor(&cursor, &inside);
    for (int i = 0; i < 2; i++) {
        bool now = (GetAsyncKeyState((i == 0) != swapped ? VK_LBUTTON : VK_RBUTTON) & 0x8000) != 0;
        if (!now && (paused || (down[i] && !inside)))
            PostMessageA(game_window, released[i], 0, 0);
        down[i] = now;
    }
}

static POINT game_base(void)
{
    POINT base = {0, 0};
    if (engine_info.pointer_base) {
        base.x = (LONG)MEM32(engine_info.pointer_base);
        base.y = (LONG)MEM32(engine_info.pointer_base + 4);
    }
    return base;
}

static LONG away_from_edge(LONG position, LONG size)
{
    return max(EDGE, min(position, size - EDGE)) - position;
}

static POINT camera_move(LONG x, LONG y)
{
    static float rest_x, rest_y;
    float factor = settings_camera_factor();
    rest_x += (float)x * factor;
    rest_y += (float)y * factor * (settings.invert_camera ? -1.0f : 1.0f);
    POINT move = {(LONG)rest_x, (LONG)rest_y};
    rest_x -= (float)move.x;
    rest_y -= (float)move.y;
    return move;
}

BOOL WINAPI pointer_get(POINT *point)
{
    POINT cursor, move = {0, 0};
    bool inside;
    *point = game_base();
    if (asked_alone)
        seen = false;
    asked_alone = true;
    if (!game_window || !engine_info.pointer || !read_cursor(&cursor, &inside))
        return TRUE;
    POINT pointer = {(LONG)MEM32(engine_info.pointer), (LONG)MEM32(engine_info.pointer + 4)};
    bool focused = pointer_focused();
    bool turn = focused && camera_held && GetTickCount() - camera_asked < CAMERA_TIMEOUT && (turning || inside);
    if (focused && inside)
        device_mouse(GetTickCount(), cursor.x, cursor.y);
    if (turn)
        device_mouse_button(GetTickCount());
    turn = turn && !pad_state.in_use;
    if (turn && !turning)
        anchor = cursor;
    if (pad_state.in_use) {
        RECT area;
        GetClientRect(game_window, &area);
        move.x = aiming ? aim.x - pointer.x : away_from_edge(pointer.x, area.right);
        move.y = aiming ? aim.y - pointer.y : away_from_edge(pointer.y, area.bottom);
        seen = false;
    } else if (turn) {
        move = camera_move(cursor.x - anchor.x, cursor.y - anchor.y);
        if (cursor.x != anchor.x || cursor.y != anchor.y)
            warp(anchor);
        seen = false;
    } else if (focused && inside && (!seen || cursor.x != last_seen.x || cursor.y != last_seen.y)) {
        move.x = cursor.x - pointer.x;
        move.y = cursor.y - pointer.y;
        last_seen = cursor;
        seen = true;
    } else if (!inside || !focused) {
        RECT area;
        GetClientRect(game_window, &area);
        move.x = away_from_edge(pointer.x, area.right);
        move.y = away_from_edge(pointer.y, area.bottom);
        seen = false;
    }
    aiming = false;
    turning = turn;
    point->x += move.x;
    point->y += move.y;
    return TRUE;
}

BOOL WINAPI pointer_set(int x, int y)
{
    POINT base = game_base();
    if (x == base.x && y == base.y)
        asked_alone = false;
    return TRUE;
}

void pointer_test_place(int x, int y)
{
    InterlockedExchange(&test_x, x);
    InterlockedExchange(&test_y, y);
}

void pointer_test_move(int x, int y)
{
    InterlockedAdd(&test_x, x);
    InterlockedAdd(&test_y, y);
}

void pointer_test_tremble(bool trembles)
{
    InterlockedExchange(&test_trembles, trembles);
}

void pointer_test_focus(bool focused)
{
    InterlockedExchange(&test_focused, focused);
}

void pointer_report(void)
{
    log_line("pointer: put back %u times, %u of them without focus, now at %ld, %ld", warps, background_warps,
             (long)test_x, (long)test_y);
}
