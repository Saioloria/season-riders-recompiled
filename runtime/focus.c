#include "focus.h"

#include <float.h>
#include <math.h>
#include <string.h>
#include <windows.h>

#include "controls.h"
#include "engine.h"
#include "engine_info.h"
#include "interact.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "pad_state.h"
#include "pages.h"
#include "pointer.h"
#include "prompts.h"
#include "view.h"

#define ITEMS 160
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
#define ACROSS 2.5f
#define CONE 1.5f
#define DEFAULT_NAME "Rider"
#define MENU_FRAMES 12
#define SMALL 150.0f

typedef enum { ITEM_BUTTON, ITEM_LIST, ITEM_SELECTOR, ITEM_SLOT, ITEM_DIALOG } kind_t;

typedef struct {
    uint32_t object, window;
    kind_t kind;
    rect_t area;
} item_t;

static item_t items[ITEMS];
static uint32_t windows[WINDOWS];
static int item_count, window_count;
static bool full_menu, on_page, active, chosen_by_player;
static uint32_t focused;
static int row;
static float scale = 1.0f;
static const char *typing;
static const char *volatile test_choice;
static struct {
    float x, y;
    int frame;
} press;

static bool is_full(uint32_t window)
{
    return view_rect(window).width >= FULL_WIDTH && strcmp(view_name(window), "GameUI") != 0;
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
    const float *edge = (const float *)(uintptr_t)(object + offset);
    rect_t outer = view_rect(object);
    return (rect_t){outer.x + edge[0] * scale, outer.y + edge[1] * scale, (edge[2] - edge[0]) * scale,
                    (edge[3] - edge[1]) * scale};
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
            if (view_enabled(child))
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

static void show_page_prompts(void)
{
    float left = 0.0f, right = 0.0f, top = 0.0f, size = ICON_SIZE * scale;
    for (int i = 0; i < window_count; i++) {
        rect_t area = view_rect(windows[i]);
        left = i ? min(left, area.x) : area.x;
        right = max(right, area.x + area.width * scale);
        top = i ? min(top, area.y) : area.y;
        prompts_add(controls_input(CONTROL_CANCEL), area.x + area.width * scale - size * 0.3f, area.y + size * 0.3f,
                    size * 0.8f);
    }
    if (!pages_can_turn())
        return;
    prompts_add(controls_input(CONTROL_PREVIOUS), left - size * 0.7f, top + size * 0.3f, size);
    prompts_add(controls_input(CONTROL_NEXT), right + size * 0.7f, top + size * 0.3f, size);
}

static void collect(void)
{
    RECT client = {0};
    window_count = item_count = 0;
    on_page = false;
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
        full_menu |= is_full(windows[i]);
    GetClientRect(pointer_window(), &client);
    scale = client.bottom ? (float)client.bottom / SCREEN_HEIGHT : 1.0f;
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

bool focus_active(void)
{
    return active;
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

static uint32_t carried_from(void)
{
    return engine_info.carried ? MEM32(engine_info.carried) : 0;
}

static item_t *first(void)
{
    item_t *best = NULL;
    for (int i = 0; i < item_count; i++)
        if (!strcmp(view_name(items[i].window), "DestroyItemDialog") && named(&items[i], "No"))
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

static item_t *nearest(const item_t *from, int x, int y, float cone)
{
    float from_x = from->area.x + from->area.width / 2, from_y = from->area.y + from->area.height / 2;
    float best_distance = 0.0f;
    item_t *best = NULL;
    for (int i = 0; i < item_count; i++) {
        float dx = items[i].area.x + items[i].area.width / 2 - from_x;
        float dy = items[i].area.y + items[i].area.height / 2 - from_y;
        float along = dx * (float)x + dy * (float)y, across = fabsf(dx * (float)y) + fabsf(dy * (float)x);
        float distance = along + across * ACROSS;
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

static void press_item(const item_t *item)
{
    press_at(item->area.x + item->area.width / 2, item->area.y + item->area.height / 2);
}

static const item_t *way_back(void)
{
    for (int i = 0; i < item_count; i++)
        if (items[i].kind == ITEM_BUTTON && (named(&items[i], "Cancel") || named(&items[i], "No") || named(&items[i], "ResumeGame")))
            return &items[i];
    return NULL;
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
    return (float *)(uintptr_t)(object + offset);
}

static float row_place(const item_t *list)
{
    float height = *number(list->object, LIST_ROW_HEIGHT);
    return list->area.y + (((float)row + 0.5f) * height + *number(list->object, SCROLL_POSITION)) * scale;
}

static int count_rows(uint32_t list)
{
    int rows = (int)engine_row_count(list);
    float height = *number(list, LIST_ROW_HEIGHT);
    return rows || height <= 0.0f ? rows : (int)(*number(list, SCROLL_HEIGHT) / height + 0.5f);
}

static bool click_row(const item_t *list, int wanted)
{
    float height = *number(list->object, LIST_ROW_HEIGHT), shown = list->area.height / scale;
    float *scroll = number(list->object, SCROLL_POSITION);
    if (wanted < 0 || wanted >= count_rows(list->object))
        return false;
    row = wanted;
    *scroll = max(min(*scroll, shown - (float)(row + 1) * height), (float)-row * height);
    press_at(list->area.x + list->area.width / 3, row_place(list));
    return true;
}

static void scroll_texts(float amount)
{
    static DWORD last;
    DWORD now = GetTickCount();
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
    if (on_page)
        return click_row(list, row + y);
    static uint32_t moved, before;
    static int direction;
    uint32_t selected = MEM32(list->object + LIST_SELECTED);
    if (moved == list->object && before == selected && direction == y) {
        moved = 0;
        return false;
    }
    moved = list->object;
    before = selected;
    direction = y;
    MEM32(list->object + LIST_MOVE) = (uint32_t)y;
    return true;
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
    if (item->kind == ITEM_LIST)
        on_page ? click_row(item, 0) : engine_choose_row(item->object, 0);
    if (options.seconds && item->kind == ITEM_LIST)
        log_line("list: %d rows", count_rows(item->object));
    if (options.seconds)
        log_line("focus: %s in %s%s", view_name(focused), view_name(item->window), carried_from() ? ", carrying" : "");
}

static void move(const item_t *item, int x, int y)
{
    if (item->kind == ITEM_LIST && y && move_in_list(item, y))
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

static float beside(const item_t *item, float size)
{
    float right = item->area.x + item->area.width;
    return item->area.width < SMALL * scale ? right - size * 0.3f : right - size / 2;
}

void focus_test_choose(const char *name)
{
    test_choice = name;
}

static const item_t *test_chosen(const item_t *item)
{
    const char *name = test_choice;
    for (int i = 0; name && i < item_count; i++) {
        if (strcmp(view_name(items[i].object), name))
            continue;
        test_choice = NULL;
        chosen_by_player = true;
        choose(&items[i]);
        return &items[i];
    }
    return item;
}

static void show_prompts(const item_t *item)
{
    float size = ICON_SIZE * scale;
    const item_t *back = way_back();
    float y = item->area.y + item->area.height / 2, right = item->area.x + item->area.width;
    if (item->kind == ITEM_LIST)
        prompts_add(controls_input(CONTROL_CLICK), right + size * 0.6f, on_page ? row_place(item) : y, size);
    else if (item->kind == ITEM_DIALOG)
        prompts_add(controls_input(CONTROL_CLICK), right, item->area.y + item->area.height, size);
    else if (item->kind == ITEM_SELECTOR)
        prompts_add("dpad_horizontal", right + size * 0.6f, y, size);
    else if (item->area.width > item->area.height * 2)
        prompts_add(controls_input(CONTROL_CLICK), beside(item, size), y, size);
    else
        prompts_add(controls_input(CONTROL_CLICK), item->area.x + item->area.width / 2, item->area.y - size * 0.4f, size);
    if (full_menu && back && back != item)
        prompts_add(controls_input(CONTROL_CANCEL), beside(back, size), back->area.y + back->area.height / 2, size);
}

static void type_letter(void)
{
    static bool pause;
    pause = !pause;
    if (typing && *typing && !pause)
        PostMessageA(pointer_window(), WM_CHAR, (WPARAM)*typing++, 1);
}

static bool enter_default(uint32_t edit)
{
    if (view_text_length(edit))
        return false;
    typing = DEFAULT_NAME;
    return true;
}

static bool type_name(const item_t *button)
{
    if (button->kind != ITEM_BUTTON || named(button, "Cancel"))
        return false;
    for (uint32_t i = 0; i < view_child_count(button->window); i++) {
        uint32_t child = view_child(button->window, i);
        if (child && view_class(child) == CLASS_EDIT && view_visible(child) && view_enabled(child))
            return enter_default(child);
        for (uint32_t k = 0; child && k < view_child_count(child); k++) {
            uint32_t inner = view_child(child, k);
            if (inner && view_class(inner) == CLASS_EDIT && view_visible(inner) && view_enabled(inner))
                return enter_default(inner);
        }
    }
    return false;
}

static void confirm(const item_t *item)
{
    if (item->kind == ITEM_SELECTOR) {
        press_arrow(item, 1);
        return;
    }
    if (item->kind != ITEM_LIST) {
        if (!type_name(item))
            press_item(item);
        return;
    }
    const item_t *button = on_page ? NULL : way_on(item);
    if (button)
        press_item(button);
    else if (on_page)
        click_row(item, row);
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

bool focus_update(const navigation_t *navigation, bool in_world)
{
    prompts_clear();
    if (!pad_state.in_use || options.original) {
        active = false;
        press.frame = 0;
        interact_stop();
        return false;
    }
    bool was_full = full_menu;
    collect();
    type_letter();
    if (was_full && !full_menu)
        active = false;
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
    if (on_page) {
        show_page_prompts();
        scroll_texts(navigation->scroll);
    }
    if (full_menu)
        active = item_count > 0;
    else if (!active && moved && (in_world || !only_bars()))
        active = item_count > 0;
    else if (active && (navigation->cancel || !item_count || (in_world && (pad_state.move_x || pad_state.move_y))))
        active = false;
    if (!active) {
        focused = 0;
        if (in_world && !on_page)
            return interact_update(navigation->confirm);
        interact_stop();
        return false;
    }
    interact_stop();
    const item_t *item = find(focused);
    if (!item || (!chosen_by_player && first()->object != focused)) {
        moved = moved && item;
        item = first();
        chosen_by_player = false;
        choose(item);
    }
    item = test_chosen(item);
    if (!press.frame) {
        if (moved)
            move(item, navigation->x, navigation->y);
        else if (navigation->confirm)
            confirm(item);
        else if (navigation->cancel && way_back())
            press_item(way_back());
        item = find(focused);
        if (item && !press.frame)
            pointer_aim(item->area.x + item->area.width / 2, item->area.y + item->area.height / 2);
    }
    if (item)
        show_prompts(item);
    return run_press();
}

void focus_menu_key(bool down, bool in_world)
{
    static bool was_down;
    static int wait;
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
