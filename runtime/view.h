#ifndef SR_VIEW_H
#define SR_VIEW_H

#include <stdbool.h>
#include <stdint.h>

#define CLASS_CURSOR 0x27
#define CLASS_VIEW 0x28
#define CLASS_WINDOW 0x29
#define CLASS_BUTTON 0x2A
#define CLASS_EDIT 0x2B
#define CLASS_TEXT_VIEW 0x2C
#define CLASS_TABLE_VIEW 0x2F
#define CLASS_VIEW_ITEM 0x39
#define CLASS_TEXT_DIALOG_VIEW 0x5F
#define CLASS_SELECTOR 0x66
#define CLASS_SLOT 0x75
#define CLASS_PERSON 0x7D
#define CLASS_THING 0x7E

#define VIEW_ROOM_ABOVE 48.0f

typedef struct {
    float x, y, width, height;
} rect_t;

typedef struct {
    uint32_t object;
    int icon;
    float size;
} cursor_hit_t;

uint32_t view_class(uint32_t object);
bool view_is_view(uint32_t object);
const char *view_name(uint32_t object);
uint32_t view_parent(uint32_t object);
uint32_t view_child_count(uint32_t object);
uint32_t view_child(uint32_t object, uint32_t index);
bool view_active(uint32_t object);
bool view_visible(uint32_t object);
bool view_enabled(uint32_t object);
void view_push_left(uint32_t object, float by);
rect_t view_rect(uint32_t object);
float view_scale(uint32_t object);
void view_enlarge(float factor);
float view_larger(uint32_t window);
uint32_t view_find(uint32_t object, const char *name);
uint32_t view_text_length(uint32_t object);
cursor_hit_t view_cursor_hit(void);
void view_place(uint32_t object, float *place);
void view_move(uint32_t object, float x, float y);
bool view_is_started(uint32_t window);
void view_center_text(uint32_t object);
bool view_text_is_centered(uint32_t object);
void view_place_part(uint32_t part, float x, float y, float width, float height);
void view_remove_click(uint32_t object, uint32_t pattern);
uint32_t view_click_script(uint32_t object);
rect_t view_local_rect(uint32_t object);
float view_menu_shift(void);
void view_place_if_needed(uint32_t part, float x, float y, float width, float height);
void view_arrange(uint32_t object, float width, float height);
void view_fit_windows(uint32_t object, float width, float height);
void view_log_tree(const char *path);

#endif
