#include "pointer.h"

#include "display.h"
#include "device.h"
#include "dock.h"
#include "engine_info.h"
#include "film.h"
#include "log.h"
#include "mouse.h"
#include "options.h"
#include "pad_state.h"
#include "recomp_types.h"
#include "settings.h"

#define CAMERA_TIMEOUT 200
#define STUCK 200
#define PAUSE 250
#define EDGE 48
#define TILTS 12

static HWND game_window;
static POINT last_seen, anchor;
static bool seen, turning, camera_held, asked_alone;
static DWORD camera_asked;
static POINT aim;
static bool aiming, gives_way;
static unsigned warps, background_warps;
static volatile LONG test_x, test_y, test_focused = 1, test_trembles, test_right;

void pointer_use_window(HWND window)
{
    game_window = window;
}

bool pointer_focused(void)
{
    if (options.simulated)
        return test_focused != 0;
    return mouse_window() && SDL_GetKeyboardFocus() == mouse_window();
}

bool pointer_gives_way(void)
{
    return gives_way;
}

static RECT whole_window(void)
{
    RECT area = {0};
    GetClientRect(display_window(), &area);
    return area;
}

static bool read_cursor(POINT *client, bool *inside)
{
    if (options.simulated) {
        static LONG side;
        side = test_trembles ? !side : 0;
        RECT window = whole_window();
        *inside = display_to_picture((float)(test_x + side), (float)test_y, window.right, window.bottom, display_scale(), client) || display_keep_in_picture(client);
        return true;
    }
    return mouse_place(client, inside);
}

static void warp(POINT client)
{
    warps++;
    background_warps += !pointer_focused();
    if (options.simulated) {
        RECT window = whole_window();
        float x, y;
        display_to_window(client, window.right, window.bottom, display_scale(), &x, &y);
        InterlockedExchange(&test_x, (LONG)x);
        InterlockedExchange(&test_y, (LONG)y);
        return;
    }
    mouse_warp(client);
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
    camera_asked = film_ticks();
}

static bool let_go(void)
{
    if (options.simulated || !mouse_let_go())
        return false;
    if (pointer_focused())
        warp(anchor);
    return true;
}

static void free_camera(void)
{
    static DWORD held_since;
    DWORD now = film_ticks();
    bool real = options.simulated ? test_right : (mouse_buttons() & SDL_BUTTON_RMASK) != 0;
    if (options.original || real || !camera_held || now - camera_asked > STUCK) {
        held_since = now;
        return;
    }
    if (now - held_since < STUCK)
        return;
    log_line("mouse: the game missed that the right button was let go");
    mouse_press(SDL_BUTTON_RIGHT, false);
    held_since = now;
}

void pointer_check_buttons(void)
{
    static const int buttons[2] = {SDL_BUTTON_LEFT, SDL_BUTTON_RIGHT};
    static bool down[2];
    static DWORD last_frame;
    bool paused = film_ticks() - last_frame > PAUSE;
    POINT cursor;
    bool inside = true;
    last_frame = film_ticks();
    if (last_frame - camera_asked >= CAMERA_TIMEOUT)
        let_go();
    free_camera();
    if (options.simulated || !read_cursor(&cursor, &inside))
        return;
    bool usable = pointer_focused() && !camera_held && !pad_state.in_use && !pad_state.by_keys;
    bool dock = dock_update(mouse_window(), display_is_fullscreen(), usable);
    gives_way = dock;
    mouse_hide(pointer_focused() && inside && !dock);
    for (int i = 0; i < 2; i++) {
        bool now = (mouse_buttons() & SDL_BUTTON_MASK(buttons[i])) != 0;
        if (!now && (paused || (down[i] && !inside)))
            mouse_press(buttons[i], false);
        down[i] = now;
    }
}

bool pointer_right_button(void)
{
    return options.simulated ? test_right != 0 : (mouse_buttons() & SDL_BUTTON_RMASK) != 0;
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

static LONG calm_height(LONG y)
{
    RECT area;
    if (!HAS_DOCK || options.original || settings.classic || !display_is_fullscreen() || (!settings.half_fullscreen && !settings.dock_at_edge))
        return y;
    display_area(&area);
    return max(TILTS, min(y, area.bottom - 1 - TILTS));
}

static POINT camera_move(float x, float y)
{
    static float rest_x, rest_y;
    float factor = (options.original ? 1.0f : settings_mouse_factor()) / display_scale();
    rest_x += x * factor;
    rest_y += y * factor * (settings.invert_camera ? -1.0f : 1.0f);
    POINT move = {(LONG)rest_x, (LONG)rest_y};
    rest_x -= (float)move.x;
    rest_y -= (float)move.y;
    return move;
}

static POINT turned(POINT cursor)
{
    float x, y;
    if (!options.simulated && mouse_hold(&x, &y))
        return camera_move(x, y);
    if (cursor.x != anchor.x || cursor.y != anchor.y)
        warp(anchor);
    return camera_move((float)(cursor.x - anchor.x), (float)(cursor.y - anchor.y));
}

void pointer_forget(void)
{
    seen = turning = false;
}

static void notice_new_size(void)
{
    static float scale;
    if (display_scale() == scale)
        return;
    scale = display_scale();
    pointer_forget();
}

BOOL WINAPI pointer_get(POINT *point)
{
    POINT cursor, move = {0, 0};
    bool inside;
    *point = game_base();
    notice_new_size();
    if (asked_alone)
        seen = false;
    asked_alone = true;
    if (!game_window || !engine_info.pointer || !read_cursor(&cursor, &inside))
        return TRUE;
    POINT pointer = {(LONG)MEM32(engine_info.pointer), (LONG)MEM32(engine_info.pointer + 4)};
    bool focused = pointer_focused();
    bool turn = focused && camera_held && film_ticks() - camera_asked < CAMERA_TIMEOUT && (turning || inside);
    if (focused && inside && mouse_is_moved_by_program())
        device_mouse_by_program(film_ticks(), cursor.x, cursor.y);
    else if (focused && inside)
        device_mouse(film_ticks(), cursor.x, cursor.y);
    if (turn)
        device_mouse_button(film_ticks());
    turn = turn && !pad_state.in_use;
    if (turn && !turning)
        anchor = cursor;
    if (!turn && let_go())
        cursor = anchor;
    if (pad_state.in_use || pad_state.by_keys) {
        RECT area;
        display_area(&area);
        move.x = aiming ? aim.x - pointer.x : away_from_edge(pointer.x, area.right);
        move.y = aiming ? aim.y - pointer.y : away_from_edge(pointer.y, area.bottom);
        seen = false;
    } else if (turn) {
        move = turned(cursor);
        seen = false;
    } else if (focused && inside && (!seen || cursor.x != last_seen.x || cursor.y != last_seen.y)) {
        move.x = cursor.x - pointer.x;
        move.y = calm_height(cursor.y) - pointer.y;
        last_seen = cursor;
        seen = true;
    } else if (!inside || !focused) {
        RECT area;
        display_area(&area);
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

void pointer_test_right(bool down)
{
    InterlockedExchange(&test_right, down);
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
