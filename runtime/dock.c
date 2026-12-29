#include "dock.h"

#include "log.h"
#include "settings.h"

#define EDGE 3.0f
#define FAR_AWAY 160.0f
#define WAIT_HALF 120
#define WAIT_WHOLE 800
#define LEAVES 700

bool dock_step(dock_t *dock, Uint64 now, float distance, bool half, bool reacts)
{
    bool at_edge = distance <= EDGE;
    if (!half && !reacts) {
        *dock = (dock_t){0};
        return false;
    }
    if (!at_edge)
        dock->reached = 0;
    else if (!dock->reached)
        dock->reached = now;
    if (at_edge && now - dock->reached >= (half ? WAIT_HALF : WAIT_WHOLE))
        dock->open = true;
    if (!dock->open || distance <= FAR_AWAY)
        dock->left = 0;
    else if (!dock->left)
        dock->left = now;
    if (dock->left && now - dock->left >= LEAVES)
        dock->open = false;
    return dock->open;
}

static float distance_to_edge(SDL_Window *window)
{
    SDL_Rect screen;
    float x, y;
    if (!SDL_GetDisplayBounds(SDL_GetDisplayForWindow(window), &screen))
        return FAR_AWAY * 2.0f;
    SDL_GetGlobalMouseState(&x, &y);
    if (x < (float)screen.x || x >= (float)(screen.x + screen.w))
        return FAR_AWAY * 2.0f;
    return SDL_min(SDL_fabsf(y - (float)screen.y), SDL_fabsf((float)(screen.y + screen.h - 1) - y));
}

bool dock_update(SDL_Window *window, bool fullscreen, bool usable)
{
    static dock_t dock;
    static int allowed = -1;
    bool half = settings.half_fullscreen, open = false;
    if (!HAS_DOCK || !window)
        return false;
    if (fullscreen && usable)
        open = dock_step(&dock, SDL_GetTicks(), distance_to_edge(window), half, settings.dock_at_edge);
    else
        dock = (dock_t){0};
    int wanted = half || open;
    if (wanted != allowed) {
        SDL_SetHint(SDL_HINT_VIDEO_MAC_FULLSCREEN_MENU_VISIBILITY, wanted ? "1" : "0");
        log_line("menu bar and Dock: %s", wanted ? "at the edge" : "away");
    }
    allowed = wanted;
    return open;
}
