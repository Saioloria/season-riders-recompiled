#include "bar.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "display.h"
#include "engine.h"
#include "engine_info.h"
#include "film.h"
#include "focus.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "pad_state.h"
#include "pages.h"
#include "paint.h"
#include "settings.h"
#include "view.h"
#include "wheel.h"
#include "words.h"

#define DESIGN_HEIGHT 768.0f
#define SMALLEST_BAR 0x26C
#define LARGEST_BAR 0x270
#define VALUE_BAR 0x274
#define MESSAGE_VALUE 0x58F2
#define HORSE_WANTED 0xE8
#define HORSE_SPEED 0xF4
#define HORSE_FASTEST 0xFC
#define ENTRY_PLACE 0x34
#define EDGE 16.0f
#define PLATE 44.0f
#define GAP 5.0f
#define SLOT 40.0f
#define SLOTS 4
#define LINE 5.0f
#define ABOVE_LINE 9.0f
#define METERS_WIDTH 316.0f
#define ICON 17.0f
#define STEPS 15
#define STEP_WIDTH 11.0f
#define STEP_GAP 3.0f
#define STEP_HEIGHT 17.0f
#define SLANT 4.0f
#define UNFOLDS 140.0f
#define AWAY 4000.0f
#define ENTRIES 7
#define FIRST_FLAT 5
#define COVERED (1 + ENTRIES + SLOTS)
#define MOVED 48
#define TURN "SeasonRidersBar"
#define COPIED "HelptButton"
#define DARK 0xE60A0D18
#define EMPTY 0x38FFFFFF
#define LIGHT 0xFFE4E8F0
#define NAME_SPACE 26.0f
#define NAME_LETTER 10.5f
#define NAME_HEIGHT 30.0f
#define LOW 0.25f
#define LEVEL_WIDTH 92.0f
#define LEVEL_HEIGHT 32.0f
#define DEPTH 130.0f
#define HIDING 220.0f

typedef struct {
    uint32_t object;
    float x, y, own_x, own_y;
} moved_t;

static const struct {
    const char *button, *picture, *key, *otherwise;
    word_t word;
} entries[ENTRIES] = {
    {"HelptButton", "question", NULL, NULL, WORD_HELP},         {"InventoryButton", "bag", "INVENTORY", "Inventory", WORDS},
    {"MedalButton", "rosette", "MEDALS", "Medals", WORDS},      {"QuestButton", "book", "GUI_QUESTLOG", "Quest Log", WORDS},
    {"CharacterSheetButton", "helmet", NULL, NULL, WORD_RIDER}, {"HorseSheetButton", "shoe", NULL, NULL, WORD_HORSE},
    {"MainMenuButton", "menu", "MAIN_MENU", "Main Menu", WORDS},
};
static const struct {
    const char *view, *picture;
    D3DCOLOR color;
} meters[] = {
    {"WellbeingBar", "heart", 0xFFFFD21E}, {"ExhaustionBar", "moon", 0xFFF0335F}, {"CleanlinessBar", "brush", 0xFFE08A45},
    {"HungerBar", "apple", 0xFF2FDC6E},    {"ThirstBar", "drop", 0xFF35B4F2},
};
static const char *const slots[SLOTS] = {"PIShort01", "PIShort02", "PIShort03", "PIShort04"};
static const D3DCOLOR speeds[] = {0xFF7FC241, 0xFFE8D63A, 0xFFF2A03A, 0xFFEE6A34, 0xFFE8352C};

static moved_t moved[MOVED];
static int moved_count;
static uint32_t gui, turn, riders_level;
static bool ready, unfolded, painted, measured;
static corner_t covered[COVERED];
static DWORD changed;
static float scale, wide, level_bottom, hidden;

static void place(uint32_t object, float x, float y)
{
    int number = 0;
    while (number < moved_count && moved[number].object != object)
        number++;
    if (!object || number == ARRAYSIZE(moved))
        return;
    moved_t *entry = &moved[number];
    rect_t now = view_local_rect(object);
    if (number == moved_count) {
        moved_count++;
        *entry = (moved_t){object, now.x, now.y, now.x, now.y};
    } else if (fabsf(now.x - entry->x) > 0.5f || fabsf(now.y - entry->y) > 0.5f) {
        entry->own_x = now.x;
        entry->own_y = now.y;
    }
    entry->x = x;
    entry->y = y;
    if (fabsf(now.x - x) > 0.05f || fabsf(now.y - y) > 0.05f)
        view_move(object, x, y);
}

static void keep_active(uint32_t button, bool active)
{
    if (button && view_active(button) != active)
        engine_set_active(button, active);
}

static void put_back(void)
{
    for (int i = 0; i < moved_count; i++)
        view_move(moved[i].object, moved[i].own_x, moved[i].own_y);
    keep_active(turn, false);
    moved_count = 0;
    turn = 0;
    ready = unfolded = false;
}

static float opening(void)
{
    float part = min((float)(film_ticks() - changed) / UNFOLDS, 1.0f);
    part = part * part * (3.0f - 2.0f * part);
    return unfolded ? part : 1.0f - part;
}

static float sunk(void)
{
    return hidden * hidden * (3.0f - 2.0f * hidden) * DEPTH;
}

static float row_top(void)
{
    return DESIGN_HEIGHT - EDGE - LINE - ABOVE_LINE - PLATE + sunk();
}

static float entry_left(int number)
{
    return wide - EDGE - (float)(ENTRIES - number) * PLATE - (float)(ENTRIES - 1 - number) * GAP;
}

static float entry_top(void)
{
    return row_top() - (PLATE + GAP) * opening();
}

static float slot_left(int number)
{
    return wide - EDGE - PLATE - GAP - (float)(SLOTS - number) * (PLATE + GAP) + GAP;
}

static uint32_t own_button(const char *name, const char *command)
{
    uint32_t button = view_find(gui, name), pattern = button ? 0 : view_find(gui, COPIED);
    if (button || !pattern)
        return button;
    button = engine_copy(pattern, gui);
    if (!button)
        return 0;
    engine_set_name(button, name);
    engine_set_click(button, command);
    return button;
}

static void place_button(uint32_t button, float left, float top, bool there)
{
    rect_t own = button ? view_local_rect(button) : (rect_t){0};
    float inset_x = (PLATE - own.width) / 2.0f, inset_y = (PLATE - own.height) / 2.0f;
    if (button)
        place(button, left + inset_x, (there ? top + inset_y : 2.0f * AWAY) - AWAY);
}

static bool is_ours(const char *name)
{
    static const char *const gone[] = {"SpeedMeter", "XP_Bar", TURN};
    for (size_t i = 0; i < ARRAYSIZE(gone); i++)
        if (!strcmp(name, gone[i]))
            return true;
    for (size_t i = 0; i < ARRAYSIZE(meters); i++)
        if (!strcmp(name, meters[i].view))
            return true;
    for (size_t i = 0; i < ENTRIES; i++)
        if (!strcmp(name, entries[i].button))
            return true;
    for (size_t i = 0; i < SLOTS; i++)
        if (!strcmp(name, slots[i]))
            return true;
    return false;
}

static void keep_others(void)
{
    const moved_t *bar = &moved[0];
    for (uint32_t i = 0; i < view_child_count(gui); i++) {
        uint32_t child = view_child(gui, i);
        if (!child || !view_is_view(child) || is_ours(view_name(child)))
            continue;
        int number = 0;
        while (number < moved_count && moved[number].object != child)
            number++;
        rect_t now = view_local_rect(child);
        bool same = number < moved_count && fabsf(now.x - moved[number].x) <= 0.5f && fabsf(now.y - moved[number].y) <= 0.5f;
        float x = same ? moved[number].own_x : now.x, y = same ? moved[number].own_y : now.y;
        place(child, x + bar->own_x, y + bar->own_y - AWAY);
    }
}

static corner_t own_place(uint32_t object)
{
    rect_t now = view_local_rect(object);
    for (int i = 0; i < moved_count; i++)
        if (moved[i].object == object && fabsf(now.x - moved[i].x) <= 0.5f && fabsf(now.y - moved[i].y) <= 0.5f)
            return (corner_t){moved[i].own_x, moved[i].own_y};
    return (corner_t){now.x, now.y};
}

static void sink(void)
{
    corner_t own = own_place(gui);
    place(gui, own.x, own.y + sunk());
    for (uint32_t i = 0; i < view_child_count(gui); i++) {
        uint32_t child = view_child(gui, i);
        if (!child || !view_is_view(child) || is_ours(view_name(child)))
            continue;
        own = own_place(child);
        place(child, own.x, own.y - sunk());
    }
}

static void hide_with_controller(bool in_world)
{
    static uint32_t before;
    uint32_t now = film_ticks();
    float step = min((float)(now - before) / HIDING, 1.0f);
    bool wanted = settings.hide_bar && pad_state.in_use && in_world && !options.original && !pages_open() && !wheel_open() && !focus_at_edge();
    hidden = max(0.0f, min(hidden + (wanted ? step : -step), 1.0f));
    before = now;
}

void bar_turn(void)
{
    unfolded = !unfolded;
    changed = film_ticks();
}

void bar_update(bool in_world)
{
    RECT area;
    uint32_t now = engine_info.engine_object && MEM32(engine_info.engine_object) ? engine_find("global/GameUI/GUIView") : 0;
    if (now != gui) {
        gui = now;
        turn = 0;
        moved_count = 0;
        ready = unfolded = false;
    }
    painted = measured = false;
    hide_with_controller(in_world);
    if (!gui || options.original || !settings.modern_bar) {
        if (gui && moved_count && (turn || hidden <= 0.0f))
            put_back();
        if (gui && hidden > 0.0f)
            sink();
        return;
    }
    display_area(&area);
    scale = (float)area.bottom / DESIGN_HEIGHT;
    wide = (float)area.right / scale;
    if (!turn)
        turn = own_button(TURN, "recomp bar");
    keep_active(turn, true);
    place(gui, 0.0f, AWAY);
    place_button(turn, wide - EDGE - PLATE, row_top(), true);
    bool shown = opening() > 0.0f;
    for (int i = 0; i < ENTRIES; i++)
        place_button(view_find(gui, entries[i].button), entry_left(i), entry_top(), shown);
    for (int i = 0; i < SLOTS; i++)
        place(view_find(gui, slots[i]), slot_left(i) + (PLATE - SLOT) / 2.0f, row_top() + (PLATE - SLOT) / 2.0f - AWAY);
    keep_others();
    if (!riders_level)
        riders_level = engine_find("global/PlayerLevel");
    ready = in_world || ready;
}

static void shape(float left, float top, float width, float height, float cut, D3DCOLOR color)
{
    const corner_t corners[] = {{left + cut, top}, {left + width, top}, {left + width, top + height - cut}, {left + width - cut, top + height}, {left, top + height}, {left, top + cut}};
    corner_t large[6];
    for (int i = 0; i < 6; i++)
        large[i] = (corner_t){corners[i].x * scale, corners[i].y * scale};
    paint_shape(large, 6, color);
}

static void slanted(float left, float top, float width, float height, float slant, D3DCOLOR color)
{
    const corner_t corners[] = {{(left + slant) * scale, top * scale}, {(left + width + slant) * scale, top * scale}, {(left + width) * scale, (top + height) * scale}, {left * scale, (top + height) * scale}};
    paint_shape(corners, 4, color);
}

static void picture(const char *name, bool dark, float x, float y, float size, float strength)
{
    char file[32];
    snprintf(file, sizeof file, "bar_%s%s", name, dark ? "_dark" : "");
    paint_picture(file, x * scale, y * scale, size * scale, ((D3DCOLOR)(strength * 255.0f + 0.5f) << 24) | 0xFFFFFF);
}

static D3DCOLOR fade(D3DCOLOR color, float strength)
{
    return ((D3DCOLOR)((float)(color >> 24) * strength + 0.5f) << 24) | (color & 0xFFFFFF);
}

static float filled(uint32_t meter)
{
    if (!meter)
        return 0.0f;
    float smallest = MEMF(meter + SMALLEST_BAR), largest = MEMF(meter + LARGEST_BAR), value = MEMF(meter + VALUE_BAR);
    return largest > smallest ? max(0.0f, min((value - smallest) / (largest - smallest), 1.0f)) : 0.0f;
}

static void draw_meter(int number, float left, float top, float width, float height)
{
    float part = filled(view_find(gui, meters[number].view)), length = width - ICON - 5.0f - SLANT * height / STEP_HEIGHT;
    bool low = part < LOW && film_ticks() % 1000 < 500;
    picture(meters[number].picture, false, left + ICON / 2.0f, top + height / 2.0f, ICON, low ? 0.45f : 1.0f);
    left += ICON + 5.0f;
    slanted(left, top, length, height, SLANT * height / STEP_HEIGHT, EMPTY);
    if (part > 0.0f)
        slanted(left, top, length * part, height, SLANT * height / STEP_HEIGHT, meters[number].color);
}

static void draw_meters(void)
{
    float top = row_top(), inside = METERS_WIDTH - 20.0f, column = (inside - 24.0f) / 4.0f;
    shape(EDGE, top, METERS_WIDTH, PLATE, 5.0f, DARK);
    draw_meter(0, EDGE + 10.0f, top + 8.0f, inside, 9.0f);
    for (int i = 1; i < (int)ARRAYSIZE(meters); i++)
        draw_meter(i, EDGE + 10.0f + (float)(i - 1) * (column + 8.0f), top + 28.0f, column, 7.0f);
}

static void draw_speed(void)
{
    uint32_t horse = pad_state_riding() ? engine_find("global/Horse") : 0;
    float width = (float)STEPS * (STEP_WIDTH + STEP_GAP) - STEP_GAP + SLANT, left = (wide - width) / 2.0f, top = row_top() + (PLATE - STEP_HEIGHT) / 2.0f;
    if (!horse || MEMF(horse + HORSE_FASTEST) <= 0.0f)
        return;
    float now = MEMF(horse + HORSE_SPEED) / MEMF(horse + HORSE_FASTEST), wanted = MEMF(horse + HORSE_WANTED) / MEMF(horse + HORSE_FASTEST);
    shape(left - 12.0f, row_top(), width + 24.0f, PLATE, 5.0f, DARK);
    for (int i = 0; i < STEPS; i++) {
        float part = max(0.0f, min(now * STEPS - (float)i, 1.0f)), at = left + (float)i * (STEP_WIDTH + STEP_GAP);
        slanted(at, top, STEP_WIDTH, STEP_HEIGHT, SLANT, EMPTY);
        if (part > 0.0f)
            slanted(at, top, STEP_WIDTH * part, STEP_HEIGHT, SLANT, speeds[i * (int)ARRAYSIZE(speeds) / STEPS]);
    }
    wanted = left + SLANT / 2.0f + max(0.0f, min(wanted, 1.0f)) * (width - SLANT);
    const corner_t mark[] = {{(wanted - 5.0f) * scale, (top - 9.0f) * scale}, {(wanted + 5.0f) * scale, (top - 9.0f) * scale}, {wanted * scale, (top - 2.5f) * scale}};
    paint_shape(mark, 3, 0xFFFFFFFF);
}

static void draw_button(const char *name, float left, float top, bool chosen, float strength)
{
    shape(left, top, PLATE, PLATE, 5.0f, fade(chosen ? LIGHT : DARK | 0xFF000000, strength));
    picture(name, chosen, left + PLATE / 2.0f, top + PLATE / 2.0f, PLATE * 0.62f, strength);
}

static void draw_entries(uint32_t hovered)
{
    float strength = opening(), top = entry_top();
    int chosen = -1;
    if (strength <= 0.0f)
        return;
    for (int i = 0; i < ENTRIES; i++) {
        bool over = hovered && hovered == view_find(gui, entries[i].button);
        draw_button(entries[i].picture, entry_left(i), top, over, strength);
        chosen = over ? i : chosen;
    }
    if (chosen < 0 || strength < 1.0f)
        return;
    const char *name = entries[chosen].key ? word_of_game(entries[chosen].key, entries[chosen].otherwise) : word(entries[chosen].word);
    float width = NAME_SPACE + NAME_LETTER * (float)strlen(name), left = min(entry_left(chosen) + (PLATE - width) / 2.0f, wide - EDGE - width);
    paint_text(name, left * scale, (top - GAP - NAME_HEIGHT) * scale, width * scale, NAME_HEIGHT * scale, true);
}

static void draw_level(void)
{
    char text[48];
    uint32_t own = view_find(gui, "PlayerLevel");
    int level = 0;
    level_bottom = 0.0f;
    if (own || !riders_level)
        return;
    engine_ask(riders_level, MESSAGE_VALUE, &level, sizeof level, 0);
    if (level <= 0)
        return;
    snprintf(text, sizeof text, "%s %d", word_of_game("LEVEL", "Level"), level);
    shape(EDGE, EDGE, LEVEL_WIDTH, LEVEL_HEIGHT, 5.0f, DARK);
    paint_text(text, EDGE * scale, EDGE * scale, LEVEL_WIDTH * scale, LEVEL_HEIGHT * scale, false);
    level_bottom = (EDGE + LEVEL_HEIGHT) * scale;
}

float bar_level_bottom(void)
{
    return ready && gui && view_visible(gui) ? level_bottom : 0.0f;
}

static void draw_line(void)
{
    float top = DESIGN_HEIGHT - EDGE - LINE + sunk(), length = wide - 2.0f * EDGE, part = filled(view_find(gui, "XP_Bar"));
    slanted(EDGE - 1.0f, top - 1.0f, length + 2.0f, LINE + 2.0f, 2.0f, DARK);
    if (part > 0.0f)
        slanted(EDGE, top, length * part, LINE, 1.5f, paint_season());
}

static void draw(void)
{
    uint32_t hovered = engine_info.hovered ? MEM32(engine_info.hovered) : 0;
    draw_line();
    draw_meters();
    draw_speed();
    draw_level();
    for (int i = 0; i < SLOTS; i++)
        shape(slot_left(i), row_top(), PLATE, PLATE, 5.0f, DARK | 0xFF000000);
    draw_button("unfold", wide - EDGE - PLATE, row_top(), hovered && hovered == turn, 1.0f);
    draw_entries(hovered);
}

static void measure(void)
{
    uint32_t objects[COVERED] = {turn};
    for (int i = 0; i < ENTRIES; i++)
        objects[1 + i] = view_find(gui, entries[i].button);
    for (int i = 0; i < SLOTS; i++)
        objects[1 + ENTRIES + i] = view_find(gui, slots[i]);
    for (int i = 0; i < COVERED; i++) {
        rect_t area = objects[i] ? view_rect(objects[i]) : (rect_t){-AWAY, -AWAY, 0.0f, 0.0f};
        covered[i] = (corner_t){area.x, area.y};
    }
    measured = true;
}

static void paint(void)
{
    painted = true;
    if (!paint_begin())
        return;
    draw();
    paint_end();
}

bool bar_replaces(uint32_t entry)
{
    if (!ready || !gui || MEM32(entry) < FIRST_FLAT || !view_visible(gui))
        return false;
    const uint32_t kept[] = {g_eax, g_ecx, g_edx};
    float x = MEMF(entry + ENTRY_PLACE), y = MEMF(entry + ENTRY_PLACE + 4);
    int number = 0;
    if (!measured)
        measure();
    while (number < COVERED && (fabsf(covered[number].x - x) > 1.0f || fabsf(covered[number].y - y) > 1.0f))
        number++;
    if (number < COVERED && !painted)
        paint();
    g_eax = kept[0];
    g_ecx = kept[1];
    g_edx = kept[2];
    return number <= ENTRIES;
}
