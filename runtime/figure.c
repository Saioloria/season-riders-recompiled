#include "figure.h"

#include <SDL3/SDL.h>
#include <windows.h>

#include "display.h"
#include "engine.h"
#include "engine_info.h"
#include "film.h"
#include "guest.h"
#include "log.h"
#include "options.h"
#include "pointer.h"
#include "view.h"

#define PAGE "/Menu/NewGameMenu"
#define FADE "/Menu/NewGameMenu/FadeOut"
#define RIDER "global/Player"
#define RIDER_CLASS 0x46
#define RIDER_DIRECTION 0xC0
#define TURNS_PER_WIDTH 2.0f
#define FULL_TURN 6.2831853f
#define WAY_BACK 200.0f
#define WIDEST (16.0f / 9.0f)

static uint32_t rider;
static float turned;
static bool on_page;

static bool is_shown(const char *path)
{
    uint32_t object = engine_find(path);
    return object && view_active(object) && view_visible(object);
}

static uint32_t find_rider(void)
{
    uint32_t found = is_shown(PAGE) ? engine_find(RIDER) : 0;
    return found && view_class(found) == RIDER_CLASS ? found : 0;
}

static void turn(float angle)
{
    *(float *)guest_pointer(rider + RIDER_DIRECTION) += angle;
    turned += angle;
}

static void turn_back(void)
{
    static Uint64 last;
    static float whole;
    Uint64 now = film_ticks();
    if (now - last > (Uint64)WAY_BACK)
        whole = turned;
    float part = whole * (float)SDL_min(now - last, 50) / WAY_BACK;
    last = now;
    turn(SDL_fabsf(part) < SDL_fabsf(turned) ? -part : -turned);
    if (options.seconds)
        log_line("figure: %.2f left on the way back", turned);
}

int figure_right_edge(int width, int height)
{
    return on_page ? SDL_min(width, (int)(((float)width + (float)height * WIDEST) / 2.0f)) : width;
}

void figure_update(void)
{
    static LONG last;
    static bool held;
    bool was_held = held;
    on_page = !options.original && engine_info.engine_object && is_shown(PAGE);
    held = !options.original && engine_info.pointer && pointer_focused() && pointer_right_button();
    if (!held && turned == 0.0f)
        return;
    uint32_t now = find_rider();
    if (!now || now != rider)
        turned = 0.0f;
    rider = now;
    if (!rider)
        return;
    if (is_shown(FADE)) {
        if (turned != 0.0f)
            turn_back();
        return;
    }
    LONG x = (LONG)MEM32(engine_info.pointer), moved = x - last;
    RECT area;
    last = x;
    display_area(&area);
    if (held && was_held && moved && area.right > 0) {
        turn(-(float)moved / (float)area.right * TURNS_PER_WIDTH * FULL_TURN);
        turned = SDL_fmodf(turned, FULL_TURN);
        if (options.seconds)
            log_line("figure: turned by %.2f", turned);
    }
}
