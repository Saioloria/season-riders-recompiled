#include "focus.h"

#include <float.h>
#include <math.h>
#include <string.h>
#include <windows.h>

#include "caption.h"
#include "display.h"
#include "controls.h"
#include "engine.h"
#include "engine_info.h"
#include "film.h"
#include "font_pictures.h"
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
#include "spacing.h"
#include "start.h"
#include "view.h"
#include "words.h"

#define ITEMS 160
#define CALM 400
#define MEETS 500
#define FADE 2800
#define APPEAR 1000
#define SKIP_AFTER 500
#define SKIP_ENDS 1500
#define SKIP_HEIGHT 0.8f
#define SKIP_GROWS 0.2f
#define FRAME_LINE 2.0f
#define FRAME_ASIDE 3.0f
#define AIM_AT_SLOT 0.08f
#define WINDOWS 24
#define WINDOW_DEPTH 4
#define SCREEN_HEIGHT 768.0f
#define FULL_WIDTH 1000.0f
#define VIEW_AREA 0x84
#define BUTTON_TEXT 0x184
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
#define BOUND_SIZE 0.9f
#define UNBOUND_SIZE 1.0f
#define UNBOUND_ASIDE 0.5f
#define OUTER_SIZE 0.8f
#define ABOVE_DIAL 17.0f
#define HEADER_MIDDLE 14.7f
#define CROSS_ASIDE 11.5f
#define SCROLLBAR 16.0f
#define MAP_HEIGHT 80.0f
#define MAP_FRAME 40.0f
#define TALL_QUESTION 300.0f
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
#define LAST_SCENE "EndSceneWindow"
#define OPENING "StartSceneWindow"
#define MENU_FRAMES 12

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
static bool full_menu, on_page, active, chosen_by_player, covered, fades;
static uint32_t place_on_page, front_window, last_carried, brought_to, came_from;
static DWORD uncovered, front_since, meets_until;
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
    static const char *const see_through[] = {"GameUI", "DiscoverInfoWindow", "QuestInfoWindow", "CompetitionWindow", "CompetitionWindowDressage"};
    for (size_t i = 0; i < ARRAYSIZE(see_through); i++)
        if (!strcmp(view_name(window), see_through[i]))
            return false;
    return view_rect(window).width >= FULL_WIDTH && shows_something(window);
}

static bool is_talk(uint32_t window)
{
    return !strcmp(view_name(window), "DialogWindow") || !strcmp(view_name(window), "TutorialDialogWindow");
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

static bool returns_already(uint32_t button, uint32_t window)
{
    if (strcmp(view_name(window), LAST_SCENE) || strcmp(view_name(button), "Quit"))
        return false;
    uint32_t back = view_find(window, "Return");
    return back && !(view_active(back) && view_visible(back) && view_enabled(back));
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
                !settings_menu_is_fixed(view_name(child)) && !returns_already(child, window))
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

static float text_width(const item_t *item)
{
    return font_pictures_width(MEM32(item->object + BUTTON_TEXT)) * scale;
}

static void show_unbound(float right, float middle, float tall)
{
    float wide = caption_width(word(WORD_NOT_BOUND), tall);
    prompts_add_caption(word(WORD_NOT_BOUND), right - wide / 2.0f, middle, wide, tall, false);
}

static void show_bound_buttons(void)
{
    float column = FLT_MAX;
    for (int i = 0; i < item_count; i++) {
        rect_t area = items[i].area;
        const char *input = settings_menu_button(view_name(items[i].object));
        if (!input)
            continue;
        prompt_edges_t edges = prompts_edges(input, area.height * BOUND_SIZE);
        float text = area.x + (area.width - text_width(&items[i])) / 2.0f;
        column = min(column, min(area.x + area.height * 0.1f, text - edges.tall * GAP_INSIDE - edges.right));
    }
    for (int i = 0; i < item_count; i++) {
        const char *input = settings_menu_button(view_name(items[i].object));
        float middle = items[i].area.y + items[i].area.height / 2, tall = items[i].area.height * BOUND_SIZE;
        if (input && *input)
            prompts_add(input, column, middle, tall);
        else if (input)
            show_unbound(column + tall * UNBOUND_ASIDE, middle, tall * UNBOUND_SIZE);
    }
}

static float row_above(float top)
{
    prompt_edges_t edges = prompts_edges(controls_input(CONTROL_PREVIOUS), ICON_SIZE * scale);
    return max(top - edges.tall * GAP_BETWEEN - edges.bottom, edges.top + edges.tall * GAP_INSIDE);
}

static rect_t map_area(void)
{
    uint32_t map = view_find(MEM32(engine_info.engine_object), "MapView");
    uint32_t round = map && view_visible(map) ? view_find(map, "TerrainMapView") : 0;
    if (!round)
        return (rect_t){FLT_MAX, 0.0f, 0.0f, 0.0f};
    rect_t area = view_rect(round);
    float frame = MAP_FRAME * usual_scale;
    return (rect_t){area.x - frame, area.y - frame, area.width * usual_scale + frame * 2.0f, area.height * usual_scale + frame * 2.0f};
}

static void show_page_prompts(void)
{
    float right = 0.0f, top = 0.0f, size = ICON_SIZE * scale, outer = size * OUTER_SIZE;
    if (!pages_settled() || !window_count)
        return;
    rect_t last = {0}, start = view_rect(windows[0]), map = map_area();
    for (int i = 0; i < window_count; i++) {
        rect_t area = view_rect(windows[i]);
        top = i ? min(top, area.y) : area.y;
        if (area.x < start.x)
            start = area;
        if (area.x + area.width * scale > right)
            last = area;
        right = max(right, area.x + area.width * scale);
    }
    const char *cancel = controls_input(CONTROL_CANCEL);
    prompt_edges_t back = prompts_edges(cancel, outer);
    float header = HEADER_MIDDLE * scale, end = right + back.tall * GAP_INSIDE + back.left + back.right;
    if (end > map.x && last.y + header - back.top < map.y + map.height)
        prompts_add_up_to(cancel, start.x - back.tall * GAP_INSIDE, start.y + header, outer);
    else
        prompts_add_behind(cancel, right, last.y + header, outer);
    if (!pages_can_turn())
        return;
    prompts_add_from(controls_input(CONTROL_PREVIOUS), start.x, row_above(top), size);
    prompts_add_up_to(controls_input(CONTROL_NEXT), min(right, map.x), row_above(top), size);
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
    for (int i = 0; i < window_count; i++) {
        covered |= is_full(windows[i]);
        fades |= is_full(windows[i]) && !is_talk(windows[i]);
    }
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

bool focus_at_edge(void)
{
    return active && !full_menu && focused;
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
    static const char *const entries[] = {"LoadGame", "Credits", "SettingsEntry", "NewGame", "Quit"};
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
    if (!item_count || settings_menu_open() || (can_resume && (!menu_choice || !strcmp(menu_choice, "ResumeGame"))))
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

static item_t *button_in(const char *window, const char *name)
{
    for (int i = 0; i < item_count; i++)
        if (!strcmp(view_name(items[i].window), window) && !strcmp(view_name(items[i].object), name))
            return &items[i];
    return NULL;
}

static item_t *first(void)
{
    item_t *best = entry_of_menu();
    if (!best)
        best = button_in(LAST_SCENE, "Return");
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

static const item_t *way_out(void)
{
    const item_t *button = button_in("RaceResultWindow", "OkButton");
    if (!button)
        button = button_in(LAST_SCENE, "Return");
    return button ? button : only_button();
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

static bool has_way_on(uint32_t object)
{
    for (uint32_t i = 0; i < view_child_count(object); i++) {
        uint32_t child = view_child(object, i);
        if (child && view_is_view(child) && view_visible(child) &&
            ((view_class(child) == CLASS_BUTTON && strncmp(view_name(child), "Cancel", strlen("Cancel"))) || has_way_on(child)))
            return true;
    }
    return false;
}

static bool rows_open(const item_t *list)
{
    return on_page || !has_way_on(list->window);
}

static bool has_cross(const item_t *item)
{
    return item->kind == ITEM_LIST && !on_page && rows_open(item);
}

static void press_cross(const item_t *item)
{
    rect_t window = view_rect(item->window);
    press_at(window.x + (window.width - CROSS_ASIDE) * scale, window.y + HEADER_MIDDLE * scale);
}

static float row_place(const item_t *list)
{
    float height = *number(list->object, LIST_ROW_HEIGHT);
    uint32_t selected = MEM32(list->object + LIST_SELECTED);
    int chosen = rows_open(list) || selected >= (uint32_t)count_rows(list->object) ? row : (int)selected;
    return list->area.y + (((float)chosen + 0.5f) * height + *number(list->object, SCROLL_POSITION)) * scale;
}

static void show_row(const item_t *list, int wanted)
{
    float height = *number(list->object, LIST_ROW_HEIGHT), shown = list->area.height / scale;
    float *scroll = number(list->object, SCROLL_POSITION);
    *scroll = max(min(*scroll, shown - (float)(wanted + 1) * height), -(float)wanted * height);
}

static bool go_to_row(const item_t *list, int wanted)
{
    if (wanted < 0 || wanted >= count_rows(list->object))
        return false;
    row = wanted;
    show_row(list, row);
    log_line("list: row %d of %d", row + 1, count_rows(list->object));
    return true;
}

static bool click_row(const item_t *list, int wanted)
{
    if (!go_to_row(list, wanted))
        return false;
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
    if (rows_open(list))
        return go_to_row(list, row + y);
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
    else if (item->kind == ITEM_LIST && rows_open(item))
        go_to_row(item, 0);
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

static bool slot_answers(uint32_t slot)
{
    uint32_t carried = carried_from(), thing = MEM32((carried ? carried : slot) + SLOT_THING), flags = MEM32(slot + SLOT_FLAGS);
    if (!thing || carried == slot)
        return carried != 0;
    return carried ? slot_takes(slot, thing) : (flags & SLOT_GIVES) && !(flags & SLOT_LOCKED);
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

static bool in_window(const item_t *item)
{
    for (int i = 0; i < window_count; i++)
        if (windows[i] == item->window)
            return !is_full(item->window) && view_rect(item->window).width < FULL_WIDTH;
    return false;
}

static bool has_neighbour(uint32_t window, int side)
{
    for (int i = 0; i < window_count; i++)
        if ((view_rect(windows[i]).x - view_rect(window).x) * (float)side > 1.0f)
            return true;
    return false;
}

static bool belongs_left(const item_t *item)
{
    rect_t window = view_rect(item->window);
    float middle = window.x + window.width * scale / 2.0f;
    if (has_neighbour(item->window, 1) || has_neighbour(item->window, -1))
        return !has_neighbour(item->window, -1);
    return item->kind == ITEM_LIST || item->area.x + item->area.width / 2.0f < middle;
}

static bool is_at_top(const item_t *item)
{
    return item->area.y + item->area.height < SCREEN_HEIGHT * usual_scale / 2.0f;
}

static float below_map(void)
{
    float lowest = 0.0f;
    for (int i = 0; i < item_count; i++)
        if (!in_window(&items[i]) && is_at_top(&items[i]))
            lowest = max(lowest, items[i].area.y + items[i].area.height);
    return lowest;
}

static void prompt_beside_price(const char *input, const item_t *item, float size)
{
    prompt_edges_t edges = prompts_edges(input, size);
    prompts_add_above(input, item->area.x - FRAME_ASIDE * 2.0f * scale - edges.tall * GAP_INSIDE - edges.right, item->area.y - ABOVE_DIAL * scale, size);
}

static void prompt_outside(const char *input, const item_t *item, float y)
{
    float size = ICON_SIZE * scale * OUTER_SIZE;
    rect_t window = view_rect(item->window);
    if (!in_window(item) && is_at_top(item))
        prompts_add_below(input, item->area.x + item->area.width / 2.0f, below_map() + FRAME_ASIDE * scale, size);
    else if (!in_window(item) && item->kind == ITEM_SLOT)
        prompt_beside_price(input, item, size);
    else if (!in_window(item))
        prompts_add_above(input, item->area.x + item->area.width / 2.0f, item->area.y, size);
    else if (belongs_left(item))
        prompts_add_up_to(input, window.x - prompts_edges(input, size).tall * GAP_INSIDE, y, size);
    else
        prompts_add_behind(input, window.x + window.width * scale, y, size);
}

static bool ends_scene(const item_t *item)
{
    return item->kind == ITEM_BUTTON && !strcmp(view_name(item->window), OPENING);
}

static bool is_word(const item_t *item)
{
    return item->kind == ITEM_BUTTON && is_full(item->window) && strcmp(view_name(item->window), LAST_SCENE);
}

static void prompt_at_button(const char *input, const item_t *item)
{
    RECT area;
    bool in_menu = is_word(item) && !ends_scene(item) && view_text_is_centered(item->object);
    float y = item->area.y + item->area.height / 2, size = button_size(item), right = item->area.x + item->area.width;
    float wide = in_menu ? text_width(item) : 0.0f;
    display_area(&area);
    if (wide > 0.0f)
        right = item->area.x + (item->area.width + wide) / 2.0f;
    if (in_window(item)) {
        size = ICON_SIZE * scale * OUTER_SIZE;
        prompts_add_up_to(input, item->area.x - FRAME_ASIDE * scale - prompts_edges(input, size).tall * GAP_INSIDE, y, size);
        return;
    }
    prompt_edges_t edges = prompts_edges(input, size);
    float place = right + edges.tall * GAP_INSIDE + edges.left;
    if (place + edges.right > (float)area.right)
        prompts_add_up_to(input, item->area.x + item->area.width - (right - item->area.x) - edges.tall * GAP_INSIDE, y, size);
    else
        prompts_add(input, place, y, size);
}

static const item_t *find_by_name(const char *name)
{
    for (int i = 0; i < item_count; i++)
        if (!strcmp(view_name(items[i].object), name))
            return &items[i];
    return NULL;
}

bool focus_wants_text(void)
{
    const item_t *field = find_by_name(NAME_FIELD);
    return field && (!pad_state.by_keys || field->object == focused);
}

static const item_t *start_button(void)
{
    return find_by_name(NAME_FIELD) ? find_by_name(NAME_DONE) : NULL;
}

static Uint64 skip_since, last_dialogue;

static float skipped(void)
{
    return skip_since ? SDL_min((float)(film_ticks() - skip_since) / SKIP_AFTER, 1.0f) : 0.0f;
}

static float show_skip(const item_t *item)
{
    RECT area;
    char key[48];
    const char *text = word(WORD_SKIP);
    float size = ICON_SIZE * scale, wide = caption_width(text, size * SKIP_HEIGHT), grown = size * (1.0f + SKIP_GROWS * skipped());
    display_area(&area);
    snprintf(key, sizeof key, "key_%s", controls_key_picture("jump"));
    prompt_edges_t edges = prompts_edges(pad_state.in_use ? controls_input(CONTROL_CANCEL) : key, size);
    float x = item->area.x + edges.left, y = item->area.y + item->area.height + edges.tall * GAP_BETWEEN + edges.top;
    if (ends_scene(item)) {
        x = item->area.x - edges.tall * (GAP_BETWEEN + GAP_INSIDE) - wide - edges.right;
        y = item->area.y + item->area.height / 2.0f;
    }
    y = min(y, (float)area.bottom - size * 0.6f);
    if (pad_state.in_use)
        prompts_add(controls_input(CONTROL_CANCEL), x, y, grown);
    else
        prompts_add_picture(key, x, y, grown, 1.0f);
    prompts_add_caption(text, x + edges.right + edges.tall * GAP_INSIDE + wide / 2.0f, y, wide, size * SKIP_HEIGHT, true);
    return y;
}

static void show_dialogue_prompts(const item_t *item)
{
    float size = ICON_SIZE * scale;
    prompts_add_up_to(controls_input(CONTROL_CLICK), item->area.x + item->area.width, show_skip(item), size);
}

static bool is_question(uint32_t window)
{
    int answers = 0;
    if (is_full(window) || !engine_info.modal_window || MEM32(engine_info.modal_window) != window)
        return false;
    for (int i = 0; i < item_count; i++) {
        if (items[i].window == window && items[i].kind != ITEM_BUTTON)
            return false;
        answers += items[i].window == window;
    }
    return answers > 1;
}

static void show_frame(const rect_t *area, float around)
{
    float aside = around * scale * 2.0f;
    prompts_add_frame(area->x + area->width / 2.0f, area->y + area->height / 2.0f, area->width + aside, area->height + aside, FRAME_LINE * scale);
}

static void show_chosen(const item_t *item)
{
    rect_t area = item->area;
    bool word = is_word(item), map = !in_window(item) && item->area.height > MAP_HEIGHT * scale;
    if (word || map || item->kind == ITEM_DIALOG || item->kind == ITEM_SELECTOR || (item->kind == ITEM_LIST && !count_rows(item->object)))
        return;
    if (item->kind == ITEM_LIST) {
        area.height = *number(item->object, LIST_ROW_HEIGHT) * scale;
        area.y = row_place(item) - area.height / 2.0f;
    }
    show_frame(&area, item->kind == ITEM_LIST ? 0.0f : FRAME_ASIDE);
}

static void show_answer(const item_t *item, const char *click)
{
    float aside = FRAME_ASIDE * scale * 2.0f, size = ICON_SIZE * scale * OUTER_SIZE;
    rect_t window = view_rect(item->window);
    float middle = item->area.x + item->area.width / 2.0f;
    if (click && window.height > TALL_QUESTION)
        prompts_add_below(click, middle, window.y + window.height * scale, size);
    else if (click)
        prompts_add_above(click, middle, item->area.y - aside / 2.0f, size);
    show_frame(&item->area, FRAME_ASIDE);
}

static const item_t *last_row(void)
{
    const char *name = settings_menu_last_row();
    return name ? find_by_name(name) : NULL;
}

static void show_prompts(const item_t *item)
{
    bool question = is_question(item->window);
    const char *click = controls_input(CONTROL_CLICK);
    const item_t *back = way_back();
    float size = ICON_SIZE * scale, right = item->area.x + item->area.width;
    float y = item->area.y + item->area.height / 2;
    if (item->kind == ITEM_LETTER)
        return;
    if (pad_state.by_keys && !question) {
        show_chosen(item);
        return;
    }
    if (question) {
        show_answer(item, pad_state.by_keys ? NULL : click);
        return;
    }
    if (item->kind == ITEM_LIST && !count_rows(item->object))
        return;
    show_chosen(item);
    if (settings_menu_waits())
        ;
    else if (item->kind == ITEM_LIST && in_window(item)) {
        rect_t window = view_rect(item->window);
        prompt_outside(click, item, row_place(item));
        if (has_cross(item))
            prompts_add_behind(controls_input(CONTROL_CANCEL), window.x + window.width * scale, window.y + HEADER_MIDDLE * scale, ICON_SIZE * scale * OUTER_SIZE);
    } else if (item->kind == ITEM_LIST)
        prompts_add_behind(click, right + SCROLLBAR * scale, row_place(item), size * OUTER_SIZE);
    else if (item->kind == ITEM_DIALOG)
        show_dialogue_prompts(item);
    else if (item->kind == ITEM_SELECTOR)
        prompts_add_behind("dpad_horizontal", right, y, size);
    else if (item->kind == ITEM_SLOT && slot_answers(item->object))
        prompt_outside(click, item, y);
    else if (item->kind == ITEM_SLOT)
        ;
    else if (item->area.width > item->area.height * 2)
        prompt_at_button(settings_menu_has_value(view_name(item->object)) ? "dpad_horizontal" : click, item);
    else
        prompt_outside(click, item, y);
    if (settings_menu_open() && last_row() && last_row() != item)
        prompt_at_button(controls_input(settings_menu_waits() ? CONTROL_MENU : CONTROL_CANCEL), last_row());
    else if (full_menu && back && back != item)
        prompt_at_button(controls_input(CONTROL_CANCEL), back);
    if (start_button() && start_button() != item)
        prompt_at_button(controls_input(CONTROL_MENU), start_button());
}

static void type_letter(void)
{
    static bool pause;
    pause = !pause;
    if (typing && *typing && !pause)
        PostMessageA(pointer_window(), WM_CHAR, (WPARAM)*typing++, 1);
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

static void prompt_behind(control_t control, uint32_t label)
{
    rect_t area = inner_area(label, VIEW_AREA);
    float size = ICON_SIZE * scale * 0.7f;
    prompts_add_behind(controls_input(control), area.x + area.width, area.y + area.height / 2.0f, size);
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
    prompt_behind(CONTROL_CANCEL, erase);
    prompt_behind(CONTROL_WINDOWS, change_case);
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
    if (pad_state.by_keys && needs_name(item) && item->kind != ITEM_EDIT) {
        choose(find_by_name(NAME_FIELD));
        press_item(find_by_name(NAME_FIELD));
        return;
    }
    if (!pad_state.by_keys && (item->kind == ITEM_EDIT || needs_name(item))) {
        open_letters();
        return;
    }
    if (pad_state.in_use && item->kind == ITEM_BUTTON && !in_window(item) && !full_menu && pages_open_with(view_name(item->object)))
        return;
    if (item->kind != ITEM_LIST) {
        note_menu_choice(item);
        press_item(item);
        return;
    }
    if (rows_open(item))
        click_row(item, row);
    else if (way_on(item))
        press_item(way_on(item));
}

static void report_cover(void)
{
    static uint32_t last;
    uint32_t cover = 0;
    for (int i = 0; i < window_count && !cover; i++)
        cover = is_full(windows[i]) ? windows[i] : 0;
    if (options.seconds && cover != last)
        log_line("the world is covered by %s", cover ? view_name(cover) : "nothing");
    last = cover;
}

static void watch_front(void)
{
    report_cover();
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
    if (pad_state_riding())
        return pad_state.may_jump && (interact_competes() || !interact_reaches());
    return !interact_reaches() && film_ticks() >= meets_until && !(pad_state.clicks && interact_shows_far());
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
    prompts_add_above("dpad_down", area.x + area.width / 2.0f, area.y, size * 1.2f);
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
    prompts_add(FOCUS_OTHER, area.x + area.width * scale / 2.0f, row_above(view_rect(windows[0]).y), ICON_SIZE * scale * OUTER_SIZE);
    if (!pressed)
        return;
    engine_click(button);
    focused = place_on_page = 0;
    chosen_by_player = false;
}

static void watch_skip(bool held, const item_t *item)
{
    static bool was_held;
    bool dialogue = item && (item->kind == ITEM_DIALOG || ends_scene(item));
    if (dialogue)
        last_dialogue = film_ticks();
    if (held && !was_held && dialogue)
        skip_since = film_ticks();
    if (!held || (item && !dialogue) || film_ticks() - last_dialogue > SKIP_ENDS)
        skip_since = 0;
    was_held = held;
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

static bool skip_by_key(bool held)
{
    const item_t *item = NULL;
    for (int i = 0; i < item_count && !item; i++)
        if (items[i].kind == ITEM_DIALOG || ends_scene(&items[i]) || is_question(items[i].window))
            item = &items[i];
    watch_skip(held, item);
    if (!item || (item->kind != ITEM_DIALOG && !ends_scene(item))) {
        press.frame = 0;
        return false;
    }
    show_skip(item);
    if (is_appearing() || in_between())
        prompts_clear();
    if (skipped() >= 1.0f && ends_scene(item)) {
        skip_since = 0;
        engine_click(item->object);
        return false;
    }
    if (!press.frame && skipped() >= 1.0f)
        press_item(item);
    return run_press();
}

static void start_at_pointer(void)
{
    float x = (float)(int32_t)MEM32(engine_info.pointer), y = (float)(int32_t)MEM32(engine_info.pointer + 4);
    for (int i = 0; i < item_count; i++) {
        const rect_t *area = &items[i].area;
        if (items[i].kind == ITEM_LIST || x < area->x || y < area->y || x > area->x + area->width || y > area->y + area->height)
            continue;
        chosen_by_player = true;
        choose(&items[i]);
        return;
    }
}

static void take_over(bool in_world)
{
    if (full_menu && pad_state.by_pointer && engine_info.pointer)
        start_at_pointer();
    else if (in_world && !full_menu && !pad_state_riding() && interact_looks_near())
        meets_until = film_ticks() + MEETS;
}

bool focus_update(const navigation_t *navigation, bool in_world)
{
    static bool by_mouse;
    prompts_clear();
    if (options.original || start_shows_logos())
        return false;
    bool was_full = full_menu, was_covered = covered, was_active = active;
    if (in_world)
        menu_choice = NULL;
    collect();
    watch_front();
    if (was_covered && !covered && fades)
        uncovered = film_ticks();
    fades &= covered;
    if (!pad_state.in_use && !pad_state.by_keys) {
        letters_stop();
        active = false;
        by_mouse = true;
        interact_stop();
        return skip_by_key(navigation->holds_key);
    }
    if (by_mouse)
        take_over(in_world);
    by_mouse = false;
    type_letter();
    watch_skip(navigation->holds_cancel, active ? find(focused) : NULL);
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
    if (navigation->cancel && !on_page && !press.frame && !letters_open() && way_out()) {
        press_item(way_out());
        return run_press();
    }
    if (settings_menu_open() && !pad_state.by_keys)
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
    if (navigation->confirm && film_ticks() - left_menu <= CALM)
        left_menu = film_ticks();
    if (!active) {
        focused = 0;
        press.frame = 0;
        if (in_world && !was_active && navigation->cancel && interact_may_get_off() && film_ticks() - left_menu > CALM)
            engine_get_off();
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
        else if (navigation->done && start_button())
            confirm(start_button());
        else if (navigation->confirm || (item->kind == ITEM_DIALOG && skipped() >= 1.0f))
            confirm(item);
        else if (navigation->cancel && settings_menu_open())
            settings_menu_back();
        else if (navigation->cancel && way_back())
            press_item(way_back());
        else if (navigation->cancel && has_cross(item))
            press_cross(item);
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
    if (pages_open() && !MEM32(engine_info.modal_window)) {
        pages_close();
        active = false;
    }
    collect();
    if (full_menu)
        return;
    for (int i = 0; i < window_count; i++) {
        uint32_t button = view_find(windows[i], "MainMenuButton");
        if (button)
            engine_click(button);
    }
}
