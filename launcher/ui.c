#include "ui.h"

#include <math.h>

#define TARGETS 160
#define IDS 512
#define WARMING 18.0f
#define SCROLLING 15.0f
#define WHEEL 78.0f
#define ROOM_ABOVE 10.0f
#define ROOM_BELOW 16.0f

typedef struct {
    int id, row, column;
    list_t list;
    bool scrolls;
    SDL_FRect area;
    float text;
} target_t;

typedef struct {
    int focus;
    float offset, goal, reach;
    SDL_FRect view;
    bool points;
} state_t;

input_t input;
bool ui_typing;

static target_t targets[TARGETS];
static int target_count;
static state_t lists[LISTS];
static list_t current, active;
static int follows;
static float warmth[IDS], amount;
static int pointed;
static bool scrolling;

void ui_begin(float seconds, bool calm)
{
    float warming = calm ? 1.0f : 1.0f - expf(-WARMING * seconds);
    amount = calm ? 1.0f : 1.0f - expf(-SCROLLING * seconds);
    for (int i = 0; i < IDS; i++)
        warmth[i] += ((ui_chosen(i) ? 1.0f : 0.0f) - warmth[i]) * warming;
    target_count = 0;
    pointed = 0;
}

bool ui_over(SDL_FRect area)
{
    return SDL_PointInRectFloat(&input.pointer, &area);
}

bool ui_chosen(int id)
{
    return id && lists[active].focus == id;
}

bool ui_pointed(int id)
{
    return id && pointed == id;
}

float ui_warmth(int id)
{
    return warmth[id];
}

float ui_list(list_t list, SDL_FRect view, bool points)
{
    current = list;
    lists[list].view = view;
    lists[list].points = points;
    scrolling = true;
    return lists[list].offset;
}

void ui_list_end(float height)
{
    state_t *list = &lists[current];
    list->reach = SDL_max(height - list->view.h, 0.0f);
    if (input.wheel != 0.0f && ui_over(list->view)) {
        list->goal -= input.wheel * WHEEL;
        input.wheel = 0.0f;
    }
    list->goal = SDL_clamp(list->goal, 0.0f, list->reach);
    list->offset += (list->goal - list->offset) * amount;
    scrolling = false;
}

float ui_scrolled(list_t list, float *part)
{
    *part = lists[list].view.h / (lists[list].view.h + lists[list].reach);
    return lists[list].reach > 1.0f ? lists[list].offset / lists[list].reach : -1.0f;
}

static bool target(int id, SDL_FRect area, int column, bool same_row)
{
    const target_t *before = target_count ? &targets[target_count - 1] : NULL;
    int row = before && before->list == current ? before->row + !same_row : 0;
    state_t *list = &lists[current];
    bool over = input.device == DEVICE_MOUSE && ui_over(area) && (!scrolling || ui_over(list->view)), pressed = false;
    if (target_count < TARGETS)
        targets[target_count++] = (target_t){id, row, column, current, scrolling, area, 0.0f};
    if (over) {
        pointed = id;
        if (input.clicked || (input.moved && list->points)) {
            list->focus = id;
            active = current;
        }
        pressed = input.clicked;
    }
    if (!pressed && input.confirm && active == current && list->focus == id)
        pressed = true;
    if (pressed)
        input.confirm = input.clicked = false;
    return pressed;
}

void ui_explained(float bottom)
{
    target_t *last = target_count ? &targets[target_count - 1] : NULL;
    if (last && last->list == current && last->scrolls)
        last->text = SDL_max(bottom - last->area.y - last->area.h, 0.0f);
}

bool ui_item(int id, SDL_FRect area)
{
    return target(id, area, 0, false);
}

bool ui_cell(int id, SDL_FRect area, int column)
{
    const target_t *before = target_count ? &targets[target_count - 1] : NULL;
    return target(id, area, column, before && before->list == current && before->column < column && before->column > 0);
}

int ui_change(int id)
{
    int x = input.x;
    if (!x || !ui_chosen(id))
        return 0;
    input.x = 0;
    return x;
}

void ui_follow(list_t list, int id)
{
    lists[list].focus = id;
    follows = 2;
}

void ui_focus(list_t list, int id)
{
    lists[list].focus = id;
    lists[list].goal = lists[list].offset = 0.0f;
}

int ui_focused(list_t list)
{
    return lists[list].focus;
}

void ui_activate(list_t list)
{
    active = list;
}

list_t ui_active(void)
{
    return active;
}

static const target_t *find(int id)
{
    for (int i = 0; i < target_count; i++)
        if (targets[i].list == active && targets[i].id == id)
            return &targets[i];
    return NULL;
}

static const target_t *in_row(int row, int column)
{
    const target_t *best = NULL;
    for (int i = 0; i < target_count; i++)
        if (targets[i].list == active && targets[i].row == row && (!best || targets[i].column == column))
            best = &targets[i];
    return best;
}

static void show(const target_t *goal)
{
    state_t *list = &lists[active];
    if (!goal->scrolls)
        return;
    float top = goal->area.y - list->view.y + list->offset, bottom = top + SDL_min(goal->area.h + goal->text, list->view.h - ROOM_ABOVE - ROOM_BELOW);
    if (goal->row == 0)
        list->goal = 0.0f;
    else if (top - ROOM_ABOVE < list->goal)
        list->goal = top - ROOM_ABOVE;
    else if (bottom + ROOM_BELOW > list->goal + list->view.h)
        list->goal = bottom + ROOM_BELOW - list->view.h;
}

static void aside(const target_t *from)
{
    const target_t *goal = NULL;
    for (int i = 0; i < target_count; i++)
        if (targets[i].list == active && targets[i].row == from->row && (targets[i].column - from->column) * input.x > 0)
            goal = &targets[i];
    if (!goal)
        return;
    lists[active].focus = goal->id;
    input.x = 0;
}

void ui_end(void)
{
    const target_t *from = find(lists[active].focus);
    int rows = 0;
    for (int i = 0; i < target_count; i++)
        if (targets[i].list == active)
            rows = targets[i].row + 1;
    if (!rows)
        return;
    if (!from) {
        lists[active].focus = in_row(0, 0)->id;
        return;
    }
    if (follows && !--follows)
        show(from);
    if (input.x)
        aside(from);
    if (!input.y)
        return;
    const target_t *goal = in_row((from->row + input.y + rows) % rows, from->column);
    lists[active].focus = goal->id;
    show(goal);
    input.y = 0;
}
