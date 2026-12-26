#include "view.h"

#include <string.h>
#include <windows.h>

#include "engine_info.h"
#include "log.h"
#include "native32.h"

#define OBJECT_CLASS 0x04
#define OBJECT_NAME 0x08
#define OBJECT_PARENT 0x28
#define OBJECT_CHILDREN 0x30
#define OBJECT_FLAGS 0x6C
#define FLAG_ACTIVE 0x0001
#define FLAG_ENABLED 0x0020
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
#define CURSOR_OBJECT 0x84
#define CURSOR_USUAL_ICON 0x340
#define CURSOR_ICON 0x344
#define CURSOR_ICON_SIZE 0x358

uint32_t view_cursor;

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
    return (const char *)(uintptr_t)(MEM32(text + 0x14) < SHORT_TEXT ? text : MEM32(text));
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

bool view_enabled(uint32_t object)
{
    return (MEM32(object + OBJECT_FLAGS) & FLAG_ENABLED) != 0;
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

rect_t view_rect(uint32_t object)
{
    rect_t rect;
    mach_enter();
    call(object, METHOD_MATRIX);
    const float *position = (const float *)(uintptr_t)(g_eax + MATRIX_POSITION);
    rect.x = position[0];
    rect.y = position[1];
    rect.width = call_float(object, METHOD_WIDTH);
    rect.height = call_float(object, METHOD_HEIGHT);
    mach_leave();
    return rect;
}

void view_place(uint32_t object, float *place)
{
    mach_enter();
    call(object, METHOD_MATRIX);
    memcpy(place, (const void *)(uintptr_t)(g_eax + MATRIX_POSITION), 3 * sizeof *place);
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
    float *axis = (float *)(uintptr_t)(place + PLACE_SCALE);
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
    ((float *)(uintptr_t)place)[0] = x;
    ((float *)(uintptr_t)place)[1] = y;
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
    float *area = (float *)(uintptr_t)(window + VIEW_AREA);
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
            set_scale(window, height / SCREEN_HEIGHT);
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

cursor_hit_t view_cursor_hit(void)
{
    if (!view_cursor || (engine_info.hovered && MEM32(engine_info.hovered)))
        return (cursor_hit_t){0, 0, 0.0f};
    int icon = (int)MEM32(view_cursor + CURSOR_ICON);
    return (cursor_hit_t){MEM32(view_cursor + CURSOR_OBJECT),
                          icon == (int)MEM32(view_cursor + CURSOR_USUAL_ICON) ? 0 : icon,
                          *(const float *)(uintptr_t)(view_cursor + CURSOR_ICON_SIZE)};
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
    log_path("cursor", view_cursor);
    log_path("object below the pointer", view_cursor ? MEM32(view_cursor + CURSOR_OBJECT) : 0);
    log_line("tree: icon %d", view_cursor_hit().icon);
    log_path("carried", engine_info.carried ? MEM32(engine_info.carried) : 0);
}

void view_log_tree(void)
{
    log_hovered();
    log_tree(MEM32(engine_info.engine_object), 0);
}
