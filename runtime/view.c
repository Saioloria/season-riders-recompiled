#include "view.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "engine.h"
#include "engine_info.h"
#include "guest.h"
#include "log.h"
#include "native32.h"

#define OBJECT_CLASS 0x04
#define OBJECT_NAME 0x08
#define OBJECT_PARENT 0x28
#define OBJECT_CHILDREN 0x30
#define OBJECT_FLAGS 0x6C
#define OBJECT_SCRIPTS 0x64
#define SCRIPT_SIZE 0x44
#define SCRIPT_EVENT 0x3C
#define SCRIPT_TEXT 0x1C
#define EVENT_CLICK 0x2914
#define FLAG_ACTIVE 0x0001
#define FLAG_VISIBLE 0x2000
#define METHOD_MATRIX 0x6C
#define METHOD_TEXT_LENGTH 0x1AC
#define METHOD_SET_AREA 0xEC
#define METHOD_CHANGED 0x7C
#define METHOD_WIDTH 0xF4
#define METHOD_HEIGHT 0xFC
#define MATRIX_POSITION 0x30
#define SHORT_TEXT 16
#define OBJECT_PLACE 0x5C
#define PLACE_SCALE 0x0C
#define VIEW_ANCHOR 0xB4
#define ANCHOR_LEFT_TOP 0x0A
#define BUTTON_TEXT_PLACE 0x1D4
#define TEXT_SIDES 0x0E
#define TEXT_MIDDLE 0x04
#define FLAG_MOVED 0x0008
#define FLAG_SCALED 0x0040
#define VIEW_AREA 0x74
#define WINDOW_LAYOUT 0x26C
#define WINDOW_OPTIONS 0x310
#define OPTION_SCREEN_SCALE 0x40
#define LAYOUT_SCREEN 0
#define LAYOUT_WIDE 1
#define LAYOUT_DIALOG 3
#define SCREEN_HEIGHT 768.0f
#define HALF_POINT 0.5f
#define CLOSE_ENOUGH 0.01f
#define LOWER_BAR "BottomBorder"
#define DESIGN_WIDTH 1024.0f
#define DIALOG_CENTER 0.42f
#define PLACED 96
#define MENUS 16
#define MENU_PARTS 24
#define FULL_WIDTH 1000.0f
#define MESSAGE_IS_ENABLED 0x2711
#define MESSAGE_IS_STARTED BASIC_MESSAGE(0x156)
#define METHOD_MESSAGE 0x08
#define CURSOR_OBJECT 0x84
#define CURSOR_USUAL_ICON 0x340
#define CURSOR_ICON 0x344
#define CURSOR_ICON_SIZE 0x358

#define ROOM_FOR_WINDOWS 622.0f

static float larger = 1.0f;

uint32_t view_class(uint32_t object)
{
    return MEM32(object + OBJECT_CLASS);
}

bool view_is_view(uint32_t object)
{
    uint32_t type = view_class(object);
    return (type >= CLASS_VIEW && type <= 0x36) || type == CLASS_VIEW_ITEM || type == 0x3B ||
           type == CLASS_TEXT_DIALOG_VIEW || type == 0x66 || (type >= 0x70 && type <= 0x76);
}

const char *view_name(uint32_t object)
{
    uint32_t text = object + OBJECT_NAME + 4;
    return (const char *)guest_pointer(MEM32(text + 0x14) < SHORT_TEXT ? text : MEM32(text));
}

uint32_t view_parent(uint32_t object)
{
    return MEM32(object + OBJECT_PARENT);
}

uint32_t view_child_count(uint32_t object)
{
    uint32_t first = MEM32(object + OBJECT_CHILDREN);
    return first ? (MEM32(object + OBJECT_CHILDREN + 4) - first) / 4 : 0;
}

uint32_t view_child(uint32_t object, uint32_t index)
{
    return MEM32(MEM32(object + OBJECT_CHILDREN) + index * 4);
}

bool view_active(uint32_t object)
{
    return (MEM32(object + OBJECT_FLAGS) & FLAG_ACTIVE) != 0;
}

bool view_visible(uint32_t object)
{
    return (MEM32(object + OBJECT_FLAGS) & FLAG_VISIBLE) != 0;
}

static bool ask(uint32_t object, uint32_t message)
{
    uint32_t answer = 0;
    mach_enter();
    uint32_t arguments[3] = {message, guest_push(&answer, sizeof answer), 0};
    g_ecx = object;
    native32_call_guest(MEM32(MEM32(object) + METHOD_MESSAGE), 3, arguments);
    guest_pop(&answer, sizeof answer);
    mach_leave();
    return answer != 0;
}

bool view_enabled(uint32_t object)
{
    return ask(object, MESSAGE_IS_ENABLED);
}

static void call(uint32_t object, uint32_t method)
{
    g_ecx = object;
    native32_call_guest(MEM32(MEM32(object) + method), 0, NULL);
}

static float call_float(uint32_t object, uint32_t method)
{
    call(object, method);
    float value = (float)X87_ST[0];
    X87_POP();
    return value;
}

static float place_of(uint32_t object, int axis)
{
    uint32_t place = MEM32(object + OBJECT_PLACE);
    return place ? ((const float *)guest_pointer(place))[axis] : 0.0f;
}

rect_t view_rect(uint32_t object)
{
    rect_t rect;
    mach_enter();
    call(object, METHOD_MATRIX);
    const float *position = (const float *)guest_pointer(g_eax + MATRIX_POSITION);
    rect.x = position[0];
    rect.y = position[1];
    rect.width = call_float(object, METHOD_WIDTH);
    rect.height = call_float(object, METHOD_HEIGHT);
    mach_leave();
    return rect;
}

float view_scale(uint32_t object)
{
    mach_enter();
    call(object, METHOD_MATRIX);
    const float *axis = (const float *)guest_pointer(g_eax);
    float scale = sqrtf(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
    mach_leave();
    return scale;
}

void view_enlarge(float factor)
{
    larger = factor;
}

float view_larger(uint32_t window)
{
    return min(larger, max(1.0f, ROOM_FOR_WINDOWS / max(view_rect(window).height, 1.0f)));
}

void view_place(uint32_t object, float *place)
{
    mach_enter();
    call(object, METHOD_MATRIX);
    memcpy(place, (const void *)guest_pointer(g_eax + MATRIX_POSITION), 3 * sizeof *place);
    mach_leave();
}

uint32_t view_find(uint32_t object, const char *name)
{
    for (uint32_t i = 0; i < view_child_count(object); i++) {
        uint32_t child = view_child(object, i);
        if (!child)
            continue;
        if (!strcmp(view_name(child), name))
            return child;
        uint32_t found = view_find(child, name);
        if (found)
            return found;
    }
    return 0;
}

uint32_t view_text_length(uint32_t object)
{
    mach_enter();
    call(object, METHOD_TEXT_LENGTH);
    uint32_t length = g_eax;
    mach_leave();
    return length;
}

static void set_scale(uint32_t object, float scale)
{
    uint32_t place = MEM32(object + OBJECT_PLACE);
    if (!place)
        return;
    float *axis = (float *)guest_pointer(place + PLACE_SCALE);
    axis[0] = axis[1] = axis[2] = scale;
    MEM32(object + OBJECT_FLAGS) = (MEM32(object + OBJECT_FLAGS) | FLAG_SCALED) & ~(uint32_t)FLAG_MOVED;
    call(object, METHOD_CHANGED);
}

void view_move(uint32_t object, float x, float y)
{
    uint32_t place = MEM32(object + OBJECT_PLACE);
    if (!place)
        return;
    mach_enter();
    ((float *)guest_pointer(place))[0] = x;
    ((float *)guest_pointer(place))[1] = y;
    MEM32(object + OBJECT_FLAGS) &= ~(uint32_t)FLAG_MOVED;
    call(object, METHOD_CHANGED);
    mach_leave();
}

static void set_area(uint32_t object, float width, float height)
{
    float edges[4] = {0.0f, 0.0f, width, height};
    uint32_t arguments[4];
    memcpy(arguments, edges, sizeof arguments);
    g_ecx = object;
    native32_call_guest(MEM32(MEM32(object) + METHOD_SET_AREA), 4, arguments);
}

static void fit_window(uint32_t window, float width, float height)
{
    float *area = (float *)guest_pointer(window + VIEW_AREA);
    float own_height = area[3] - area[1];
    switch (MEM32(window + WINDOW_LAYOUT)) {
    case LAYOUT_SCREEN:
        set_area(window, width, height);
        break;
    case LAYOUT_WIDE:
        if (own_height <= 0.0f)
            break;
        set_area(window, own_height * width / height, own_height);
        set_scale(window, height / own_height);
        break;
    case LAYOUT_DIALOG:
        if (MEM32(window + WINDOW_OPTIONS) & OPTION_SCREEN_SCALE)
            set_scale(window, height / SCREEN_HEIGHT * view_larger(window));
        break;
    }
}

void view_fit_windows(uint32_t object, float width, float height)
{
    if (view_class(object) == CLASS_WINDOW) {
        mach_enter();
        fit_window(object, width, height);
        mach_leave();
    }
    for (uint32_t i = 0; i < view_child_count(object); i++)
        if (view_child(object, i))
            view_fit_windows(view_child(object, i), width, height);
}

bool view_is_started(uint32_t window)
{
    return ask(window, MESSAGE_IS_STARTED);
}

static void move_if_needed(uint32_t object, float x, float y)
{
    if (fabsf(place_of(object, 0) - x) > 0.5f || fabsf(place_of(object, 1) - y) > 0.5f)
        view_move(object, x, y);
}

void view_center_text(uint32_t object)
{
    MEM32(object + VIEW_ANCHOR) = ANCHOR_LEFT_TOP;
    MEM32(object + BUTTON_TEXT_PLACE) = (MEM32(object + BUTTON_TEXT_PLACE) & ~(uint32_t)TEXT_SIDES) | TEXT_MIDDLE;
}

bool view_text_is_centered(uint32_t object)
{
    return (MEM32(object + BUTTON_TEXT_PLACE) & TEXT_SIDES) == TEXT_MIDDLE;
}

void view_place_part(uint32_t part, float x, float y, float width, float height)
{
    mach_enter();
    set_area(part, width, height);
    mach_leave();
    view_move(part, x, y);
}

uint32_t view_click_script(uint32_t object)
{
    uint32_t scripts = MEM32(object + OBJECT_SCRIPTS);
    for (uint32_t entry = scripts ? MEM32(scripts + 4) : 0; entry && entry < MEM32(scripts + 8); entry += SCRIPT_SIZE)
        if (MEM32(entry + SCRIPT_EVENT) == EVENT_CLICK)
            return entry + SCRIPT_TEXT;
    return 0;
}

rect_t view_local_rect(uint32_t object)
{
    rect_t rect = view_rect(object);
    rect.x = place_of(object, 0);
    rect.y = place_of(object, 1);
    return rect;
}

void view_remove_click(uint32_t object, uint32_t pattern)
{
    uint32_t scripts = MEM32(object + OBJECT_SCRIPTS);
    if (!scripts || scripts == MEM32(pattern + OBJECT_SCRIPTS)) {
        MEM32(object + OBJECT_SCRIPTS) = 0;
        return;
    }
    for (uint32_t entry = MEM32(scripts + 4); entry && entry < MEM32(scripts + 8); entry += SCRIPT_SIZE)
        if (MEM32(entry + SCRIPT_EVENT) == EVENT_CLICK)
            MEM32(entry + SCRIPT_EVENT) = 0;
}

static float menu_shift;

float view_menu_shift(void)
{
    return menu_shift;
}

void view_place_if_needed(uint32_t part, float x, float y, float width, float height)
{
    rect_t rect = view_local_rect(part);
    if (fabsf(rect.x - x) > 0.5f || fabsf(rect.y - y) > 0.5f || fabsf(rect.width - width) > 0.5f ||
        fabsf(rect.height - height) > 0.5f)
        view_place_part(part, x, y, width, height);
}

static bool is_ours(uint32_t part)
{
    return !strncmp(view_name(part), "Settings", 8) || !strncmp(view_name(part), "Letters", 7);
}

typedef struct {
    uint32_t window;
    float width, height;
    int count;
    uint32_t parts[MENU_PARTS];
    float left[MENU_PARTS];
} menu_t;

void view_push_left(uint32_t object, float by)
{
    move_if_needed(object, -by, place_of(object, 1));
}

static bool holds_views(uint32_t part)
{
    if (view_is_view(part))
        return true;
    for (uint32_t i = 0; i < view_child_count(part); i++)
        if (view_child(part, i) && view_is_view(view_child(part, i)))
            return true;
    return false;
}

static bool fills_menu(uint32_t part)
{
    return !strcmp(view_name(part), "Background") || (view_is_view(part) && view_rect(part).width >= FULL_WIDTH);
}

static void read_menu(menu_t *menu, float width, float height)
{
    const float *area = (const float *)guest_pointer(menu->window + VIEW_AREA);
    float own_height = area[3] - area[1];
    menu->width = width;
    menu->height = height;
    mach_enter();
    set_area(menu->window, DESIGN_WIDTH, own_height);
    mach_leave();
    for (uint32_t i = 0; i < view_child_count(menu->window) && menu->count < MENU_PARTS; i++) {
        uint32_t part = view_child(menu->window, i);
        if (!part || is_ours(part) || !holds_views(part) || fills_menu(part))
            continue;
        int known = 0;
        while (known < menu->count && menu->parts[known] != part)
            known++;
        if (known < menu->count)
            continue;
        menu->parts[menu->count] = part;
        menu->left[menu->count++] = place_of(part, 0);
    }
    mach_enter();
    set_area(menu->window, own_height * width / height, own_height);
    mach_leave();
}

static void arrange_menu(uint32_t window, float width, float height)
{
    static menu_t menus[MENUS];
    int number = 0;
    while (number < MENUS && menus[number].window && menus[number].window != window)
        number++;
    if (number == MENUS)
        return;
    menu_t *menu = &menus[number];
    if (!menu->window || menu->width != width || menu->height != height) {
        menu->window = window;
        read_menu(menu, width, height);
    }
    float shift = menu_shift = max(0.0f, (width * SCREEN_HEIGHT / height - DESIGN_WIDTH) / 2.0f);
    for (uint32_t i = 0; i < view_child_count(window); i++) {
        uint32_t part = view_child(window, i);
        for (int k = 0; part && k < menu->count; k++)
            if (menu->parts[k] == part)
                move_if_needed(part, menu->left[k] + shift, place_of(part, 1));
    }
}

typedef struct {
    uint32_t window;
    float width, height, larger;
} placed_t;

static void enlarge_window(uint32_t window, float scale)
{
    if (fabsf(view_scale(window) - scale) < CLOSE_ENOUGH)
        return;
    mach_enter();
    set_scale(window, scale);
    mach_leave();
}

static float kept_inside(float place, float length, float room)
{
    return max(0.0f, min(place, room - length));
}

static void arrange_free_window(uint32_t window, float width, float height)
{
    static placed_t placed[PLACED];
    static int count;
    int number = 0;
    while (number < count && placed[number].window != window)
        number++;
    if (number == PLACED)
        return;
    if (number == count)
        placed[count++] = (placed_t){window, DESIGN_WIDTH, SCREEN_HEIGHT, 1.0f};
    placed_t *last = &placed[number];
    float wanted = view_larger(window);
    if (last->width == width && last->height == height && last->larger == wanted)
        return;
    float ratio = height / last->height, scale = height / SCREEN_HEIGHT, x = width / 2.0f + (place_of(window, 0) - last->width / 2.0f) * ratio, y = place_of(window, 1) * ratio;
    if (last->larger != wanted) {
        rect_t rect = view_rect(window);
        x = kept_inside(x + rect.width * scale * (last->larger - wanted) / 2.0f, rect.width * scale * wanted, width);
        y = kept_inside(y + rect.height * scale * (last->larger - wanted) / 2.0f, rect.height * scale * wanted, height);
    }
    view_move(window, x, y);
    last->larger = wanted;
    last->width = width;
    last->height = height;
}

static void center_dialog(uint32_t window, float width, float height)
{
    float scale = height / SCREEN_HEIGHT * view_larger(window);
    rect_t rect = view_rect(window);
    move_if_needed(window, (width - rect.width * scale) / 2.0f,
                   max(0.0f, height * DIALOG_CENTER - rect.height * scale / 2.0f));
}

static uint32_t child_named(uint32_t object, const char *name)
{
    for (uint32_t i = 0; object && i < view_child_count(object); i++)
        if (view_child(object, i) && !strcmp(view_name(view_child(object, i)), name))
            return view_child(object, i);
    return 0;
}

static void meet_edges(uint32_t window, float height)
{
    float missing = (height / SCREEN_HEIGHT - 1.0f) * HALF_POINT;
    if (fabsf(place_of(window, 0) - missing) > CLOSE_ENOUGH)
        view_move(window, missing, missing);
}

void view_arrange(uint32_t object, float width, float height)
{
    uint32_t modal = engine_info.modal_window ? MEM32(engine_info.modal_window) : 0;
    for (uint32_t i = 0; i < view_child_count(object); i++) {
        uint32_t child = view_child(object, i);
        if (!child || !view_active(child))
            continue;
        uint32_t layout = view_class(child) == CLASS_WINDOW ? MEM32(child + WINDOW_LAYOUT) : LAYOUT_SCREEN;
        if (layout == LAYOUT_WIDE && !strcmp(view_name(object), "Menu"))
            arrange_menu(child, width, height);
        else if (layout == LAYOUT_WIDE && child_named(child, LOWER_BAR))
            meet_edges(child, height);
        else if (layout == LAYOUT_DIALOG && (MEM32(child + WINDOW_OPTIONS) & OPTION_SCREEN_SCALE)) {
            enlarge_window(child, height / SCREEN_HEIGHT * view_larger(child));
            child == modal ? center_dialog(child, width, height) : arrange_free_window(child, width, height);
        }
        if (view_is_view(child) || view_class(child) != CLASS_PERSON)
            view_arrange(child, width, height);
    }
}

static void log_tree(uint32_t object, int depth)
{
    if (!object || depth > 24)
        return;
    if (view_is_view(object) && view_visible(object)) {
        rect_t rect = view_rect(object);
        log_line("tree: %*s%s, class %02X, flags %08X, %.0f %.0f %.0f %.0f", depth * 2, "", view_name(object),
                 view_class(object), MEM32(object + OBJECT_FLAGS), rect.x, rect.y, rect.width, rect.height);
    }
    for (uint32_t i = 0; i < view_child_count(object); i++)
        log_tree(view_child(object, i), depth + 1);
}

static uint32_t find_cursor(void)
{
    uint32_t root = engine_info.engine_object ? MEM32(engine_info.engine_object) : 0;
    uint32_t cursor = child_named(child_named(child_named(root, "Mission"), "GameUI"), "Cursor");
    return cursor && view_class(cursor) == CLASS_CURSOR ? cursor : 0;
}

cursor_hit_t view_cursor_hit(void)
{
    uint32_t view_cursor = find_cursor();
    if (!view_cursor || (engine_info.hovered && MEM32(engine_info.hovered)))
        return (cursor_hit_t){0, 0, 0.0f};
    int icon = (int)MEM32(view_cursor + CURSOR_ICON);
    return (cursor_hit_t){MEM32(view_cursor + CURSOR_OBJECT),
                          icon == (int)MEM32(view_cursor + CURSOR_USUAL_ICON) ? 0 : icon,
                          *(const float *)guest_pointer(view_cursor + CURSOR_ICON_SIZE)};
}

static void log_path(const char *what, uint32_t object)
{
    char path[256] = "";
    if (!object)
        return;
    log_line("tree: %s: class %02X at %08X", what, view_class(object), object);
    for (int i = 0; object && i < 12; i++, object = view_parent(object)) {
        strcat_s(path, sizeof path, view_name(object));
        strcat_s(path, sizeof path, " < ");
    }
    log_line("tree: %s", path);
}

static void log_hovered(void)
{
    log_path("view below the pointer", engine_info.hovered ? MEM32(engine_info.hovered) : 0);
    log_path("cursor", find_cursor());
    log_path("object below the pointer", view_cursor_hit().object);
    log_line("tree: icon %d", view_cursor_hit().icon);
    log_path("carried", engine_info.carried ? MEM32(engine_info.carried) : 0);
}

static void log_objects(uint32_t object, bool in_world, int depth)
{
    if (!object || depth > 24)
        return;
    char where[80] = "";
    if (in_world) {
        float place[3];
        view_place(object, place);
        snprintf(where, sizeof where, ", place %.2f %.2f %.2f%s", place[0], place[1], place[2], view_active(object) && view_visible(object) ? "" : ", hidden");
    }
    log_line("tree: %*s%s, class %02X at %08X%s, flags %08X%s", depth * 2, "", view_name(object), view_class(object), object, where,
             MEM32(object + OBJECT_FLAGS), view_is_view(object) && view_is_started(object) ? ", started" : "");
    for (uint32_t i = 0; i < view_child_count(object); i++)
        log_objects(view_child(object, i), in_world, depth + 1);
}

void view_log_tree(const char *path)
{
    if (*path) {
        uint32_t player = strcmp(path, "global") ? 0 : engine_find("global/Player");
        log_objects(player ? view_parent(player) : engine_find(path), !strncmp(path, "global", 6), 0);
        return;
    }
    log_hovered();
    log_tree(MEM32(engine_info.engine_object), 0);
}
