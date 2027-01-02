#include "pages.h"

#include <windows.h>

#include "display.h"
#include "engine.h"
#include "engine_info.h"
#include "film.h"
#include "focus.h"
#include "log.h"
#include "options.h"
#include "pad_state.h"
#include "pointer.h"
#include "view.h"

#define MESSAGE_START BASIC_MESSAGE(0x13F)
#define MESSAGE_STOP BASIC_MESSAGE(0x140)
#define BAG "global/InventoryWindow"
#define RIDER 0
#define HORSE 1
#define MAP 5
#define PAGES 19
#define GAP 12.0f
#define SCREEN_HEIGHT 768.0f
#define LOWEST 0.42f
#define NONE (-1)
#define SETTLE 150
#define OPENING 1500
#define CLOSING 1000
#define LOOK 200
#define READY 700

static const char *const names[PAGES][PAGE_WINDOWS] = {
    {"global/CharacterSheet", "global/InventoryWindow"},
    {"global/HorseSheet", "global/InventoryWindow"},
    {"global/QuestWindow", NULL},
    {"global/MedalWindow", NULL},
    {"global/HelpWindow", NULL},
    {"global/MapWindow", NULL},
    {"global/JorvikShopWindow", "global/InventoryWindow"},
    {"global/FirgroveShopWindow", "global/InventoryWindow"},
    {"global/HillcrestShopWindow", "global/InventoryWindow"},
    {"global/ValedaleShopWindow", "global/InventoryWindow"},
    {"global/MeanderShopWindow", "global/InventoryWindow"},
    {"global/CapePointShopWindow", "global/InventoryWindow"},
    {"global/PineHillShopWindow", "global/InventoryWindow"},
    {"global/BayridgeShopWindow", "global/InventoryWindow"},
    {"global/BeauvistaShopWindow", "global/InventoryWindow"},
    {"global/RockvilleShopWindow", "global/InventoryWindow"},
    {"global/CodPointShopWindow", "global/InventoryWindow"},
    {"global/CoyoteRanchShopWindow", "global/InventoryWindow"},
    {"global/SnakeBiteShopWindow", "global/InventoryWindow"},
};

static int page = NONE, last_page;
static DWORD opened, closed;
static bool seen, was_started;

static uint32_t window_of(int number, int place)
{
    return names[number][place] ? engine_find(names[number][place]) : 0;
}

static bool is_shown(uint32_t window)
{
    return window && view_active(window) && view_visible(window);
}

static bool is_started(uint32_t window)
{
    return window && view_is_started(window);
}

static bool is_opening(void)
{
    return !was_started && film_ticks() - opened < OPENING;
}

static void send(int number, uint32_t message)
{
    for (int i = 0; i < PAGE_WINDOWS; i++) {
        uint32_t window = window_of(number, i);
        bool started = is_started(window) || (message == (uint32_t)MESSAGE_STOP && is_opening());
        if (window && started != (message == MESSAGE_START))
            engine_message(window, message, 0, 0);
    }
}

static void arrange(void)
{
    RECT area;
    float total = 0.0f, usual;
    display_area(&area);
    usual = (float)area.bottom / SCREEN_HEIGHT;
    for (int i = 0; i < PAGE_WINDOWS; i++) {
        uint32_t window = window_of(page, i);
        if (window)
            total += (view_rect(window).width + (i ? GAP : 0.0f)) * usual * view_larger(window);
    }
    float left = ((float)area.right - total) / 2.0f;
    for (int i = 0; i < PAGE_WINDOWS; i++) {
        uint32_t window = window_of(page, i);
        if (!window)
            continue;
        rect_t rect = view_rect(window);
        float scale = usual * view_larger(window);
        view_move(window, left, max(VIEW_ROOM_ABOVE * usual, (float)area.bottom * LOWEST - rect.height * scale / 2.0f));
        left += (rect.width + GAP) * scale;
    }
}

static void open_page(int number)
{
    page = number;
    opened = film_ticks();
    seen = was_started = false;
    if (number < MAP)
        last_page = number;
    send(number, MESSAGE_START);
    arrange();
    if (options.seconds)
        log_line("page: %s", names[number][0]);
}

void pages_close(void)
{
    if (page != NONE)
        send(page, MESSAGE_STOP);
    page = NONE;
    closed = film_ticks();
}

static void turn(int step)
{
    int next = (page + step + MAP) % MAP;
    pages_close();
    open_page(next);
}

static int find_open(void)
{
    int open = PAGES - 1;
    while (open != NONE && !is_started(window_of(open, 0)))
        open--;
    if (open == NONE && is_started(engine_find(BAG)))
        open = last_page == HORSE ? HORSE : RIDER;
    return open;
}

static void take_over(bool switched)
{
    static DWORD last, since;
    static int found = NONE;
    DWORD now = film_ticks();
    if (!pad_state.in_use || now - closed < CLOSING || (now - last < LOOK && !switched))
        return;
    last = now;
    int open = find_open();
    if (open != found)
        since = now;
    found = open;
    if (open != NONE && (switched || now - since >= READY))
        open_page(open);
}

void pages_update(const page_buttons_t *buttons, bool in_world)
{
    static page_buttons_t was;
    static bool used_pad;
    bool switched = pad_state.in_use && !used_pad;
    bool map = buttons->map && !was.map, windows = buttons->windows && !was.windows;
    bool previous = buttons->previous && !was.previous, next = buttons->next && !was.next;
    was = *buttons;
    used_pad = pad_state.in_use;
    if (options.original)
        return;
    if (page != NONE) {
        seen |= is_shown(window_of(page, 0));
        was_started |= is_started(window_of(page, 0));
        if (!in_world || !pad_state.in_use || (!is_started(window_of(page, 0)) && !is_opening()))
            page = NONE;
    }
    if (!in_world || (page == NONE && focus_fills_screen()))
        return;
    if (page == NONE)
        take_over(switched);
    if (map || windows) {
        bool same = page != NONE && (page == MAP) == map;
        pages_close();
        if (!same)
            open_page(map ? MAP : last_page);
    } else if (pages_can_turn() && previous != next) {
        turn(next ? 1 : -1);
    }
}

void pages_show(int number)
{
    if (page == NONE && number >= 0 && number < PAGES)
        open_page(number);
}

bool pages_open(void)
{
    return page != NONE;
}

bool pages_any_window(void)
{
    for (int i = 0; i < PAGES * PAGE_WINDOWS; i++)
        if (is_started(window_of(i / PAGE_WINDOWS, i % PAGE_WINDOWS)))
            return true;
    return false;
}

bool pages_show_map(void)
{
    return page == MAP;
}

bool pages_change_to(const char *button)
{
    static const char *const buttons[] = {"CharacterSheetButton", "HorseSheetButton", "QuestButton", "MedalButton", "HelptButton"};
    int wanted = !strcmp(button, "InventoryButton") ? (last_page == HORSE ? HORSE : RIDER) : 0;
    while (strcmp(button, "InventoryButton") && wanted < (int)ARRAYSIZE(buttons) && strcmp(buttons[wanted], button))
        wanted++;
    if (wanted >= (int)ARRAYSIZE(buttons))
        return false;
    bool same = page == wanted;
    pages_close();
    if (!same)
        open_page(wanted);
    return true;
}

bool pages_open_with(const char *button)
{
    static const char *const buttons[] = {"CharacterSheetButton", "HorseSheetButton", "QuestButton", "MedalButton", "HelptButton"};
    for (int i = 0; page == NONE && i < (int)ARRAYSIZE(buttons); i++) {
        if (strcmp(buttons[i], button) || is_started(window_of(i, 0)))
            continue;
        open_page(i);
        return true;
    }
    return false;
}

bool pages_settled(void)
{
    return seen && film_ticks() - opened > SETTLE;
}

bool pages_can_turn(void)
{
    return page != NONE && page < MAP;
}

bool pages_with_items(void)
{
    return page != NONE && names[page][1];
}

int pages_windows(uint32_t *windows)
{
    int count = 0;
    for (int i = 0; page != NONE && i < PAGE_WINDOWS; i++)
        if (is_shown(window_of(page, i)))
            windows[count++] = window_of(page, i);
    return count;
}
