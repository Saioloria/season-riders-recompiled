#include "focus.h"

#include <float.h>
#include <math.h>
#include <string.h>
#include <windows.h>

#include "display.h"
#include "controls.h"
#include "engine.h"
#include "engine_info.h"
#include "film.h"
#include "guest.h"
#include "interact.h"
#include "letters.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "pad_state.h"
#include "pages.h"
#include "pointer.h"
#include "prompts.h"
#include "quest_log.h"
#include "saving.h"
#include "settings_menu.h"
#include "view.h"

#define ITEMS 160
#define CALM 400
#define FADE 2800
#define APPEAR 1000
#define AIM_AT_SLOT 0.08f
#define WINDOWS 24
#define WINDOW_DEPTH 4
#define SCREEN_HEIGHT 768.0f
#define FULL_WIDTH 1000.0f
#define VIEW_AREA 0x84
#define LIST_SELECTED 0x434
#define LIST_MOVE 0x43C
#define LIST_ROW_HEIGHT 0x3E4
#define SCROLL_POSITION 0x258
#define SCROLL_HEIGHT 0x260
#define SCROLL_SPEED 500.0f
#define SELECTOR_LEFT 0x2DC
#define SELECTOR_RIGHT 0x2EC
#define ICON_SIZE 40.0f
#define LEAST_ICON 22.0f
#define SLOT_KIND 0x26C
#define SLOT_TAKES 0x274
#define SLOT_THING 0x2B4
#define SLOT_FLAGS 0x2B8
#define SLOT_GIVES 1
#define SLOT_OPEN 2
#define SLOT_LOCKED 4
#define THING_OWNED 0xD4
#define THING_GROUP 0xDC
#define THING_FLAGS 0x1FC
#define THING_CAN_GO 1
#define KIND_WASTE 3
#define KIND_SALE 4
#define LOOK_FOR_GAMES 2000
#define ACROSS 2.5f
#define CONE 1.5f
#define CENTERED 0.1f
#define BACK_PENALTY 30.0f
#define DEFAULT_NAME "Rider"
#define NAME_FIELD "PlayerNameEdit"
#define NAME_DONE "StartGameButton"
#define MENU_FRAMES 12
#define SMALL 200.0f

typedef enum { ITEM_BUTTON, ITEM_LIST, ITEM_SELECTOR, ITEM_SLOT, ITEM_DIALOG, ITEM_EDIT, ITEM_LETTER } kind_t;

typedef struct {
    uint32_t object, window;
    kind_t kind;
    rect_t area;
} item_t;

static item_t items[ITEMS];
static uint32_t windows[WINDOWS];
static int item_count, window_count;
static const char *menu_choice;
static bool full_menu, on_page, active, chosen_by_player, covered;
static uint32_t place_on_page, front_window, last_carried, brought_to, came_from;
static DWORD uncovered, front_since;
static uint32_t focused;
static int row;
static float scale = 1.0f, usual_scale = 1.0f;
static const char *typing;
static const char *volatile wanted_choice;
static struct {
    float x, y;
    int frame;
} press;

static bool shows_something(uint32_t window)
{
    for (uint32_t i = 0; i < view_child_count(window); i++) {
        uint32_t child = view_child(window, i);
        if (child && view_is_view(child) && view_active(child) && view_visible(child))
            return true;
    }
    return false;
}

static bool is_full(uint32_t window)
{
    static const char *const see_through[] = {"GameUI", "DiscoverInfoWindow", "CompetitionWindow", "CompetitionWindowDressage"};
    for (size_t i = 0; i < ARRAYSIZE(see_through); i++)
        if (!strcmp(view_name(window), see_through[i]))
            return false;
    return view_rect(window).width >= FULL_WIDTH && shows_something(window);
}

static void find_windows(uint32_t object, int depth)
{
    for (uint32_t i = 0; i < view_child_count(object) && window_count < WINDOWS; i++) {
        uint32_t child = view_child(object, i);
        if (!child)
            continue;
        if (view_class(child) == CLASS_WINDOW && view_active(child) && view_visible(child))
            windows[window_count++] = child;
        if (depth < WINDOW_DEPTH && view_class(child) != CLASS_WINDOW)
            find_windows(child, depth + 1);
    }
}

static void add_item(uint32_t object, uint32_t window, kind_t kind, rect_t area)
{
    if (item_count < ITEMS && area.width > 0 && area.height > 0)
        items[item_count++] = (item_t){object, window, kind, area};
}

static rect_t inner_area(uint32_t object, uint32_t offset)
{
    const float *edge = (const float *)guest_pointer(object + offset);
    rect_t outer = view_rect(object);
    float size = view_scale(object);
    return (rect_t){outer.x + edge[0] * size, outer.y + edge[1] * size, (edge[2] - edge[0]) * size, (edge[3] - edge[1]) * size};
}

static void find_items(uint32_t object, uint32_t window)
{
    for (uint32_t i = 0; i < view_child_count(object); i++) {
        uint32_t child = view_child(object, i);
        if (!child || !view_is_view(child) || !view_active(child) || !view_visible(child))
            continue;
        rect_t area = inner_area(child, VIEW_AREA);
        switch (view_class(child)) {
        case CLASS_BUTTON:
            if (view_enabled(child) && strcmp(view_name(child), QUEST_LOG_SWITCH) &&
                !settings_menu_is_fixed(view_name(child)))
                add_item(child, window, ITEM_BUTTON, area);
            break;
        case CLASS_TABLE_VIEW:
            add_item(child, window, ITEM_LIST, area);
            continue;
        case CLASS_SELECTOR:
            add_item(child, window, ITEM_SELECTOR, area);
            break;
        case CLASS_TEXT_DIALOG_VIEW:
            add_item(child, window, ITEM_DIALOG, area);
            continue;
        case CLASS_SLOT:
            add_item(child, window, ITEM_SLOT, area);
            break;
        case CLASS_EDIT:
            if (!strcmp(view_name(child), NAME_FIELD))
                add_item(child, window, ITEM_EDIT, area);
            break;
        }
        find_items(child, window);
    }
}

static void find_quick_slots(void)
{
    static const char *const names[] = {"PIShort01", "PIShort02", "PIShort03", "PIShort04"};
    uint32_t bar = view_find(MEM32(engine_info.engine_object), "GUIView");
    for (size_t i = 0; bar && i < ARRAYSIZE(names); i++) {
        uint32_t slot = view_find(bar, names[i]);
        if (slot && view_visible(slot))
            add_item(slot, bar, ITEM_SLOT, inner_area(slot, VIEW_AREA));
    }
}

static void show_bound_buttons(void)
{
    for (int i = 0; i < item_count; i++) {
        const char *input = settings_menu_button(view_name(items[i].object));
        rect_t area = items[i].area;
        if (input)
            prompts_add(input, area.x + area.height * 0.1f, area.y + area.height / 2, area.height * 0.9f);
    }
}

static void show_page_prompts(void)
{
    float left = 0.0f, right = 0.0f, top = 0.0f, size = ICON_SIZE * scale;
    if (!pages_settled())
        return;
    for (int i = 0; i < window_count; i++) {
        rect_t area = view_rect(windows[i]);
        left = i ? min(left, area.x) : area.x;
        right = max(right, area.x + area.width * scale);
        top = i ? min(top, area.y) : area.y;
        prompts_add(controls_input(CONTROL_CANCEL), area.x + area.width * scale - size * 0.32f, area.y + size * 0.32f,
                    size * 0.65f);
    }
    if (!pages_can_turn())
        return;
    float y = max(top - size * 0.6f, size * 0.55f);
    prompts_add(controls_input(CONTROL_PREVIOUS), left + size * 0.5f, y, size);
    prompts_add(controls_input(CONTROL_NEXT), right - size * 0.5f, y, size);
}

static void collect(void)
{
    RECT client = {0};
    window_count = item_count = 0;
    on_page = covered = false;
    if (!engine_info.engine_object || !MEM32(engine_info.engine_object))
        return;
    uint32_t modal = engine_info.modal_window ? MEM32(engine_info.modal_window) : 0;
    bool page = on_page = !modal && pages_open();
    if (modal)
        windows[window_count++] = modal;
    else if (page)
        window_count = pages_windows(windows);
    else
        find_windows(MEM32(engine_info.engine_object), 1);
    full_menu = modal || page;
    if (page && !pages_settled())
        return;
    for (int i = 0; i < window_count; i++)
        covered |= is_full(windows[i]);
    full_menu |= covered;
    display_area(&client);
    scale = usual_scale = client.bottom ? (float)client.bottom / SCREEN_HEIGHT : 1.0f;
    for (int i = 0; i < window_count; i++)
        if (modal || page || is_full(windows[i]))
            scale = max(scale, view_scale(windows[i]));
    for (int i = 0; i < window_count; i++)
        if (!full_menu || modal || page || is_full(windows[i]))
            find_items(windows[i], windows[i]);
    if (page && pages_with_items())
        find_quick_slots();
    if (!full_menu || modal || page || item_count)
        return;
    full_menu = false;
    for (int i = 0; i < window_count; i++)
        find_items(windows[i], windows[i]);
}

static bool only_bars(void)
{
    for (int i = 0; i < item_count; i++)
        if (strcmp(view_name(items[i].window), "GameUI"))
            return false;
    return true;
}

bool focus_fills_screen(void)
{
    return full_menu || covered;
}

bool focus_shows_world(void)
{
    return !focus_fills_screen() && film_ticks() - uncovered > FADE;
}

bool focus_active(void)
{
    return active;
}

const char *focus_chosen(void)
{
    return active && focused ? view_name(focused) : "nothing";
}

static item_t *find(uint32_t object)
{
    for (int i = 0; i < item_count; i++)
        if (items[i].object == object)
            return &items[i];
    return NULL;
}

static bool named(const item_t *item, const char *start)
{
    return !strncmp(view_name(item->object), start, strlen(start));
}

static bool is_way_back(const item_t *item)
{
    return item->kind == ITEM_BUTTON && (named(item, "Cancel") || named(item, "No") || named(item, "ResumeGame"));
}

static uint32_t carried_from(void)
{
    return engine_info.carried ? MEM32(engine_info.carried) : 0;
}

static bool has_saved_games(void)
{
    static DWORD looked;
    static bool found;
    if (looked && film_ticks() - looked < LOOK_FOR_GAMES)
        return found;
    looked = film_ticks();
    bool before = found;
    found = saving_has_games();
    if (options.seconds && found != before)
        log_line("menu: there are saved games");
    return found;
}

static const char *menu_entry(void)
{
    static const char *const entries[] = {"LoadGame", "Credits", "SettingsEntry", "NewGame"};
    for (size_t i = 0; i < ARRAYSIZE(entries); i++)
        if (menu_choice && !strcmp(menu_choice, entries[i]))
            return entries[i];
    return has_saved_games() ? "LoadGame" : NULL;
}

static item_t *entry_of_menu(void)
{
    item_t *entry = NULL;
    bool can_resume = false;
    const char *wanted = NULL;
    for (int i = 0; i < item_count; i++) {
        if (strcmp(view_name(items[i].window), "MainMenu"))
            return NULL;
        can_resume |= named(&items[i], "ResumeGame") && view_enabled(items[i].object);
    }
    if (!item_count || settings_menu_open() || (can_resume && !menu_choice))
        return NULL;
    wanted = menu_entry();
    for (int i = 0; wanted && i < item_count; i++)
        if (!strcmp(view_name(items[i].object), wanted))
            entry = &items[i];
    return entry;
}

static void note_menu_choice(const item_t *item)
{
    static char name[24];
    if (strcmp(view_name(item->window), "MainMenu") || settings_menu_open())
        return;
    SDL_strlcpy(name, view_name(item->object), sizeof name);
    menu_choice = name;
}

static item_t *first(void)
{
    item_t *best = entry_of_menu();
    if (best)
        return best;
    for (int i = 0; i < item_count; i++)
        if (!strcmp(view_name(items[i].window), "DestroyItemDialog") && named(&items[i], "No"))
            return &items[i];
    for (int i = 0; i < item_count; i++)
        if (letters_open() && items[i].object == letters_first())
            return &items[i];
    for (int i = 0; i < item_count; i++)
        if (full_menu && named(&items[i], "SaveAnd"))
            return &items[i];
    for (int i = 0; i < item_count; i++)
        if (full_menu && (strstr(view_name(items[i].object), "Yes") || !strcmp(view_name(items[i].object), "ResumeGame")))
            return &items[i];
    for (int i = 0; i < item_count; i++) {
        bool hud = !strcmp(view_name(items[i].window), "GameUI");
        bool best_hud = best && !strcmp(view_name(best->window), "GameUI");
        if (!best || (best_hud && !hud) || (best_hud == hud && items[i].area.y < best->area.y - 1.0f) ||
            (best_hud == hud && fabsf(items[i].area.y - best->area.y) <= 1.0f && items[i].area.x < best->area.x))
            best = &items[i];
    }
    return best;
}

static float beside(float place, float start, float length)
{
    return max(max(start - place, place - start - length), 0.0f);
}

static item_t *nearest(const item_t *from, int x, int y, float cone)
{
    float from_x = from->area.x + from->area.width / 2, from_y = from->area.y + from->area.height / 2;
    float best_distance = 0.0f;
    item_t *best = NULL;
    for (int i = 0; i < item_count; i++) {
        float dx = items[i].area.x + items[i].area.width / 2 - from_x;
        float dy = items[i].area.y + items[i].area.height / 2 - from_y;
        float along = dx * (float)x + dy * (float)y, across = fabsf(dx * (float)y) + fabsf(dy * (float)x);
        if (full_menu && y)
            across = beside(from_x, items[i].area.x, items[i].area.width) + across * CENTERED;
        float distance = along + across * ACROSS + (is_way_back(&items[i]) ? BACK_PENALTY * scale : 0.0f);
        if (items[i].object == from->object || along < 4.0f || across > along * cone ||
            (best && distance >= best_distance))
            continue;
        best = &items[i];
        best_distance = distance;
    }
    return best;
}

static item_t *next(const item_t *from, int x, int y)
{
    item_t *ahead = nearest(from, x, y, CONE);
    return ahead ? ahead : nearest(from, x, y, FLT_MAX);
}

static void press_at(float x, float y)
{
    press.x = x;
    press.y = y;
    press.frame = 1;
}

static float aim_at(const item_t *item)
{
    return item->area.y + item->area.height * (item->kind == ITEM_SLOT ? AIM_AT_SLOT : 0.5f);
}

static void press_item(const item_t *item)
{
    press_at(item->area.x + item->area.width / 2, aim_at(item));
}

static const item_t *way_back(void)
{
    for (int i = 0; i < item_count; i++)
        if (is_way_back(&items[i]))
            return &items[i];
    return NULL;
}

static const item_t *only_button(void)
{
    const item_t *only = NULL;
    for (int i = 0; i < item_count; i++) {
        if (!strcmp(view_name(items[i].window), "GameUI"))
            continue;
        if (only || items[i].kind != ITEM_BUTTON)
            return NULL;
        only = &items[i];
    }
    return only;
}

static const item_t *way_on(const item_t *list)
{
    for (int i = 0; i < item_count; i++)
        if (items[i].kind == ITEM_BUTTON && items[i].window == list->window && !named(&items[i], "Cancel"))
            return &items[i];
    return NULL;
}

static float *number(uint32_t object, uint32_t offset)
{
    return (float *)guest_pointer(object + offset);
}

static int count_rows(uint32_t list)
{
    int rows = (int)engine_row_count(list);
    float height = *number(list, LIST_ROW_HEIGHT);
    return rows || height <= 0.0f ? rows : (int)(*number(list, SCROLL_HEIGHT) / height + 0.5f);
}

int focus_count_rows(uint32_t list)
{
    return count_rows(list);
}

static float row_place(const item_t *list)
{
    float height = *number(list->object, LIST_ROW_HEIGHT);
    uint32_t selected = MEM32(list->object + LIST_SELECTED);
    int chosen = on_page || selected >= (uint32_t)count_rows(list->object) ? row : (int)selected;
    return list->area.y + (((float)chosen + 0.5f) * height + *number(list->object, SCROLL_POSITION)) * scale;
}

static void show_row(const item_t *list, int wanted)
{
    float height = *number(list->object, LIST_ROW_HEIGHT), shown = list->area.height / scale;
    float *scroll = number(list->object, SCROLL_POSITION);
    *scroll = max(min(*scroll, shown - (float)(wanted + 1) * height), -(float)wanted * height);
}

static bool click_row(const item_t *list, int wanted)
{
    if (wanted < 0 || wanted >= count_rows(list->object))
        return false;
    row = wanted;
    show_row(list, row);
    press_at(list->area.x + list->area.width / 3, row_place(list));
    return true;
}

static void scroll_texts(float amount)
{
    static DWORD last;
    DWORD now = film_ticks();
    float seconds = (float)min(now - last, 100) / 1000.0f;
    last = now;
    for (int i = 0; i < window_count && amount != 0.0f; i++) {
        for (uint32_t k = 0; k < view_child_count(windows[i]); k++) {
            uint32_t text = view_child(windows[i], k);
            if (!text || view_class(text) != CLASS_TEXT_VIEW || !view_visible(text))
                continue;
            float hidden = *number(text, SCROLL_HEIGHT) - view_rect(text).height;
            float *scroll = number(text, SCROLL_POSITION);
            *scroll = min(0.0f, max(*scroll - amount * SCROLL_SPEED * seconds, min(0.0f, -hidden)));
        }
    }
}

static bool move_in_list(const item_t *list, int y)
{
    int wanted = (int)MEM32(list->object + LIST_SELECTED) + y;
    if (on_page)
        return click_row(list, row + y);
    if (wanted < 0 || wanted >= count_rows(list->object) || !engine_choose_row(list->object, (uint32_t)wanted))
        return false;
    show_row(list, wanted);
    log_line("list: row %d of %d", wanted + 1, count_rows(list->object));
    return true;
}

static void enter_list(const item_t *list)
{
    uint32_t selected = MEM32(list->object + LIST_SELECTED);
    if (selected >= (uint32_t)count_rows(list->object))
        selected = 0;
    if (engine_choose_row(list->object, selected))
        show_row(list, (int)selected);
}

static void press_arrow(const item_t *selector, int x)
{
    rect_t arrow = inner_area(selector->object, x > 0 ? SELECTOR_RIGHT : SELECTOR_LEFT);
    press_at(arrow.x + arrow.width / 2, arrow.y + arrow.height / 2);
}

static void choose(const item_t *item)
{
    focused = item->object;
    row = 0;
    if (item->kind == ITEM_LIST && on_page)
        click_row(item, 0);
    else if (item->kind == ITEM_LIST)
        enter_list(item);
    if (options.seconds && item->kind == ITEM_LIST)
        log_line("list: %d rows", count_rows(item->object));
    if (options.seconds)
        log_line("focus: %s in %s%s", view_name(focused), view_name(item->window), carried_from() ? ", carrying" : "");
    if (options.seconds && item->kind == ITEM_SLOT)
        log_line("focus: slot kind %u, flags %X, thing %X", MEM32(focused + SLOT_KIND), MEM32(focused + SLOT_FLAGS), MEM32(focused + SLOT_THING));
}

static bool slot_takes(uint32_t slot, uint32_t thing)
{
    uint32_t kind = MEM32(slot + SLOT_KIND), flags = MEM32(slot + SLOT_FLAGS);
    bool owned = MEM32(thing + THING_OWNED) != 0;
    if (!(flags & SLOT_OPEN) || (flags & SLOT_LOCKED))
        return false;
    if (kind == KIND_WASTE || kind == KIND_SALE)
        return owned && (MEM32(thing + THING_FLAGS) & THING_CAN_GO);
    return (owned || !MEM32(slot + SLOT_THING)) && (MEM32(slot + SLOT_TAKES) & MEM32(thing + THING_GROUP));
}

static int place_rank(const item_t *place, const item_t *source, uint32_t thing)
{
    bool in_bag = !strcmp(view_name(source->window), "InventoryWindow");
    if (place->kind != ITEM_SLOT || place == source || !slot_takes(place->object, thing))
        return 0;
    uint32_t kind = MEM32(place->object + SLOT_KIND);
    bool taken = MEM32(place->object + SLOT_THING) != 0;
    if (kind == KIND_SALE)
        return in_bag ? 4 : 0;
    if (kind == KIND_WASTE)
        return 0;
    if (in_bag && named(place, "EQ_"))
        return 3;
    if (in_bag && named(place, "PIShort"))
        return taken ? 0 : 2;
    return !in_bag && !taken && !strcmp(view_name(place->window), "InventoryWindow") ? 1 : 0;
}

static void follow_thing(void)
{
    uint32_t carried = carried_from(), before = last_carried;
    last_carried = carried;
    const item_t *start = carried || !brought_to || press.frame ? NULL : find(came_from);
    if (start) {
        if (focused == brought_to)
            choose(start);
        brought_to = came_from = 0;
    }
    if (!carried || carried == before)
        return;
    const item_t *source = find(carried);
    brought_to = came_from = 0;
    uint32_t thing = source && source->kind == ITEM_SLOT ? MEM32(carried + SLOT_THING) : 0;
    if (!thing || focused != carried)
        return;
    const item_t *best = NULL;
    int rank = 0;
    for (int i = 0; i < item_count; i++) {
        int other = place_rank(&items[i], source, thing);
        if (other > rank) {
            rank = other;
            best = &items[i];
        }
    }
    if (!best)
        return;
    choose(best);
    chosen_by_player = true;
    brought_to = best->object;
    came_from = carried;
}

static void move(const item_t *item, int x, int y)
{
    if (item->kind == ITEM_LIST && y && move_in_list(item, y))
        return;
    if (x && settings_menu_change(view_name(item->object), x))
        return;
    if (item->kind == ITEM_SELECTOR && x) {
        press_arrow(item, x);
        return;
    }
    const item_t *target = next(item, x, y);
    if (!target)
        return;
    chosen_by_player = true;
    choose(target);
}

void focus_choose(const char *name)
{
    wanted_choice = name;
}

static const item_t *asked_choice(const item_t *item)
{
    const char *name = wanted_choice;
    for (int i = 0; name && i < item_count; i++) {
        if (strcmp(view_name(items[i].object), name))
            continue;
        wanted_choice = NULL;
        chosen_by_player = true;
        choose(&items[i]);
        return &items[i];
    }
    return item;
}

static float button_size(const item_t *item)
{
    return max(LEAST_ICON * scale, min(item->area.height * 1.1f, ICON_SIZE * scale));
}

static void prompt_at_button(const char *input, const item_t *item)
{
    RECT area;
    float right = item->area.x + item->area.width, y = item->area.y + item->area.height / 2, size = button_size(item);
    display_area(&area);
    if (item->area.width < SMALL * scale && !is_full(item->window))
        prompts_add(input, right - size * 0.6f, y, size * 0.9f);
    else
        prompts_add(input, min(right + size * 0.5f, (float)area.right - size * 0.6f), y, size);
}

static void show_prompts(const item_t *item)
{
    const char *click = controls_input(CONTROL_CLICK);
    const item_t *back = way_back();
    float size = ICON_SIZE * scale, right = item->area.x + item->area.width, bottom = item->area.y + item->area.height;
    float y = item->area.y + item->area.height / 2;
    if (item->kind == ITEM_LETTER)
        return;
    if (item->kind == ITEM_LIST)
        prompts_add(click, right + size * 0.6f, row_place(item), size * 0.8f);
    else if (item->kind == ITEM_DIALOG)
        prompts_add(click, right - size * 0.6f, bottom + size * 0.1f, size);
    else if (item->kind == ITEM_SELECTOR)
        prompts_add("dpad_horizontal", right + size * 0.6f, y, size);
    else if (item->kind == ITEM_SLOT)
        prompts_add(click, right - size * 0.1f, bottom - size * 0.1f, size * 0.6f);
    else if (item->area.width > item->area.height * 2)
        prompt_at_button(settings_menu_has_value(view_name(item->object)) ? "dpad_horizontal" : click, item);
    else
        prompts_add(click, item->area.x + item->area.width / 2, item->area.y - size * 0.4f, size * 0.8f);
    if (full_menu && back && back != item)
        prompt_at_button(controls_input(CONTROL_CANCEL), back);
}

static void type_letter(void)
{
    static bool pause;
    pause = !pause;
    if (typing && *typing && !pause)
        PostMessageA(pointer_window(), WM_CHAR, (WPARAM)*typing++, 1);
}

static const item_t *find_by_name(const char *name)
{
    for (int i = 0; i < item_count; i++)
        if (!strcmp(view_name(items[i].object), name))
            return &items[i];
    return NULL;
}

static void open_letters(void)
{
    RECT area;
    const item_t *pattern = find_by_name(NAME_DONE), *field = find_by_name(NAME_FIELD);
    display_area(&area);
    if (!pattern || !field)
        return;
    letters_start(pattern->window, pattern->object, (float)area.right / scale);
    press_item(field);
}

static bool needs_name(const item_t *button)
{
    const item_t *field = find_by_name(NAME_FIELD);
    return field && !strcmp(view_name(button->object), NAME_DONE) && !view_text_length(field->object);
}

static void keep_letters(void)
{
    uint32_t keys[LETTER_KEYS];
    int count = letters_keys(keys), kept = 0;
    for (int i = 0; i < item_count; i++)
        for (int k = 0; k < count; k++)
            if (items[i].object == keys[k]) {
                items[kept] = items[i];
                items[kept++].kind = ITEM_LETTER;
                break;
            }
    item_count = kept;
}

static void prompt_before(control_t control, uint32_t label)
{
    rect_t area = inner_area(label, VIEW_AREA);
    float size = ICON_SIZE * scale * 0.7f;
    prompts_add(controls_input(control), area.x - size * 0.55f, area.y + area.height / 2, size);
}

static bool leave_letters(const navigation_t *navigation, const item_t *done, const item_t *field)
{
    const item_t *key = find(focused);
    if (!navigation->y || !key || press.frame)
        return false;
    for (int i = 0; i < item_count; i++)
        if (letters_has(items[i].object) && (items[i].area.y - key->area.y) * (float)navigation->y > 1.0f)
            return false;
    letters_stop();
    chosen_by_player = true;
    choose(navigation->y > 0 ? done : field);
    return true;
}

static void use_letters(const navigation_t *navigation, const item_t *done, const item_t *field)
{
    uint32_t erase, change_case;
    if (!done || !field || navigation->done) {
        letters_stop();
        if (field && !view_text_length(field->object))
            typing = DEFAULT_NAME;
        return;
    }
    if (navigation->cancel && !view_text_length(field->object)) {
        letters_stop();
        choose(field);
        return;
    }
    if (navigation->cancel)
        letters_erase();
    if (navigation->change)
        letters_change_case();
    letters_labels(&erase, &change_case);
    prompt_before(CONTROL_CANCEL, erase);
    prompt_before(CONTROL_WINDOWS, change_case);
    prompt_at_button(controls_input(CONTROL_MENU), done);
}

static void confirm(const item_t *item)
{
    if (item->kind == ITEM_SELECTOR) {
        press_arrow(item, 1);
        return;
    }
    if (item->kind == ITEM_LETTER) {
        letters_press(item->object);
        return;
    }
    if (item->kind == ITEM_EDIT || needs_name(item)) {
        open_letters();
        return;
    }
    if (item->kind != ITEM_LIST) {
        note_menu_choice(item);
        press_item(item);
        return;
    }
    const item_t *button = on_page ? NULL : way_on(item);
    if (button)
        press_item(button);
    else if (on_page)
        click_row(item, row);
}

static void watch_front(void)
{
    uint32_t front = covered && window_count ? windows[0] : 0;
    if (front != front_window)
        front_since = film_ticks();
    front_window = front;
}

static bool is_appearing(void)
{
    return front_window && film_ticks() - front_since < APPEAR;
}

static bool run_press(void)
{
    if (!press.frame)
        return false;
    pointer_aim(press.x, press.y);
    press.frame++;
    if (press.frame > 12)
        press.frame = 0;
    return press.frame >= 5 && press.frame < 8;
}

static uint32_t find_sign(void)
{
    uint32_t signs = engine_find("global/TutorialView"), phone = engine_find("global/GameUI/GUIView/Phone");
    if (phone && view_active(phone) && view_visible(phone))
        return phone;
    for (uint32_t i = 0; signs && i < view_child_count(signs); i++) {
        uint32_t sign = view_child(signs, i);
        if (sign && view_is_view(sign) && view_active(sign) && view_visible(sign) && view_enabled(sign))
            return sign;
    }
    return 0;
}

static DWORD left_menu;

static bool click_jumps(void)
{
    if (!pad_state.jump)
        return false;
    return pad_state_riding() ? pad_state.may_jump : !interact_reaches();
}

bool focus_takes_click(void)
{
    return active || film_ticks() - left_menu <= CALM || !click_jumps();
}

static bool use_sign(const navigation_t *navigation)
{
    uint32_t sign = find_sign();
    if (!sign)
        return false;
    rect_t area = inner_area(sign, VIEW_AREA);
    float size = ICON_SIZE * scale;
    prompts_add("dpad_down", area.x + area.width / 2.0f, area.y - size * 0.6f, size * 1.2f);
    if (navigation->y <= 0)
        return false;
    engine_click(sign);
    return true;
}

static void use_quest_log(bool pressed)
{
    uint32_t button = quest_log_button();
    if (!button)
        return;
    rect_t area = view_rect(button);
    rect_t window = view_rect(windows[0]);
    float size = ICON_SIZE * scale, close = window.x + window.width * scale - size * 0.32f;
    prompts_add(FOCUS_OTHER, min(area.x + area.width * scale + size * 0.4f, close - size * 0.7f), area.y + area.height * scale / 2.0f, size * 0.65f);
    if (!pressed)
        return;
    engine_click(button);
    focused = place_on_page = 0;
    chosen_by_player = false;
}

static bool in_between(void)
{
    for (int i = 0; i < window_count; i++) {
        if (!strcmp(view_name(windows[i]), "Loader"))
            return true;
        for (uint32_t k = 0; k < view_child_count(windows[i]); k++) {
            uint32_t child = view_child(windows[i], k);
            if (child && view_is_view(child) && !strncmp(view_name(child), "FadeOut", 7) && view_active(child) && view_visible(child))
                return true;
        }
    }
    return false;
}

bool focus_update(const navigation_t *navigation, bool in_world)
{
    prompts_clear();
    if (options.original)
        return false;
    bool was_full = full_menu, was_covered = covered;
    if (in_world)
        menu_choice = NULL;
    collect();
    watch_front();
    if (was_covered && !covered)
        uncovered = film_ticks();
    if (!pad_state.in_use) {
        letters_stop();
        active = false;
        press.frame = 0;
        interact_stop();
        return false;
    }
    type_letter();
    if (was_full && !full_menu) {
        active = false;
        left_menu = film_ticks();
    }
    bool moved = navigation->x || navigation->y;
    if (on_page && navigation->cancel && !press.frame) {
        const item_t *source = find(carried_from());
        if (source) {
            choose(source);
            press_item(source);
        } else {
            pages_close();
            active = false;
            return false;
        }
    }
    if (navigation->cancel && !on_page && !press.frame && !letters_open() && only_button()) {
        press_item(only_button());
        return run_press();
    }
    if (settings_menu_open())
        show_bound_buttons();
    if (on_page) {
        show_page_prompts();
        use_quest_log(navigation->other);
        scroll_texts(navigation->scroll);
    }
    if (full_menu)
        active = item_count > 0;
    else if (!active && moved && !(in_world && navigation->y > 0 && find_sign()) && (in_world || !only_bars()))
        active = item_count > 0;
    else if (active && (navigation->cancel || !item_count || (in_world && (pad_state.move_x || pad_state.move_y))))
        active = false;
    navigation_t rest = *navigation;
    if (letters_open()) {
        const item_t *done = find_by_name(NAME_DONE), *field = find_by_name(NAME_FIELD);
        bool left = done && field && letters_has(focused) && leave_letters(navigation, done, field);
        if (!left)
            use_letters(navigation, done, field);
        rest.cancel = false;
        if (left)
            rest.x = rest.y = 0;
        else if (letters_open())
            keep_letters();
        else if (done && !navigation->cancel)
            focused = done->object;
        moved = rest.x || rest.y;
        active = item_count > 0;
    }
    navigation = &rest;
    if (!active) {
        focused = 0;
        press.frame = 0;
        if (in_world && !on_page && focus_shows_world())
            return !use_sign(navigation) &&
                   interact_update(navigation->confirm && !click_jumps() && film_ticks() - left_menu > CALM);
        interact_stop();
        return false;
    }
    interact_stop();
    const item_t *item = find(focused);
    const item_t *start = on_page && find(place_on_page) ? find(place_on_page) : first();
    if (!item || (!chosen_by_player && start->object != focused)) {
        moved = moved && item;
        item = start;
        chosen_by_player = false;
        choose(item);
    }
    follow_thing();
    item = find(focused);
    item = asked_choice(item);
    if (item->kind == ITEM_LIST)
        MEM32(item->object + LIST_MOVE) = 0;
    if (!press.frame) {
        if (moved)
            move(item, navigation->x, navigation->y);
        else if (navigation->confirm)
            confirm(item);
        else if (navigation->cancel && settings_menu_open())
            settings_menu_back();
        else if (navigation->cancel && way_back())
            press_item(way_back());
        item = find(focused);
        if (item && !press.frame)
            pointer_aim(item->area.x + item->area.width / 2, aim_at(item));
    }
    if (item && on_page)
        place_on_page = item->object;
    if (item)
        show_prompts(item);
    if (is_appearing() || in_between())
        prompts_clear();
    return run_press();
}

static bool resume_game(void)
{
    uint32_t menu = view_find(MEM32(engine_info.engine_object), "MainMenu");
    uint32_t button = menu && view_is_started(menu) ? view_find(menu, "ResumeGame") : 0;
    if (!button || !view_enabled(button) || MEM32(engine_info.modal_window))
        return false;
    engine_click(button);
    return true;
}

void focus_open_menu(void)
{
    uint32_t button = view_find(MEM32(engine_info.engine_object), "MainMenuButton");
    if (button)
        engine_click(button);
}

void focus_menu_key(bool down, bool in_world)
{
    static bool was_down;
    static int wait;
    if (down && !was_down && settings_menu_open()) {
        settings_menu_back();
        was_down = down;
        return;
    }
    if (down && !was_down && !in_world && !options.original && !letters_open() && resume_game()) {
        was_down = down;
        return;
    }
    if (down && !was_down && in_world)
        wait = MENU_FRAMES;
    was_down = down;
    if (!wait || --wait || !in_world || options.original)
        return;
    collect();
    if (full_menu)
        return;
    for (int i = 0; i < window_count; i++) {
        uint32_t button = view_find(windows[i], "MainMenuButton");
        if (button)
            engine_click(button);
    }
}
