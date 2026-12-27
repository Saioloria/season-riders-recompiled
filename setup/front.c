#include "front.h"

#include <string.h>

#include "log.h"
#include "options.h"
#include "parts.h"
#include "phrases.h"
#include "pictures.h"
#include "scene.h"
#include "system.h"
#include "ui.h"

#define LEFT 462.0f
#define WIDTH 750.0f
#define PANEL 186.0f
#define TITLE_TOP 96.0f
#define TITLE_SIZE 58.0f
#define TITLE_LINE 66.0f
#define LIST_TOP 208.0f
#define ROW 74.0f
#define ROW_SIZE 30.0f
#define VALUE_WIDTH 250.0f
#define ARROW 44.0f
#define ACTIONS 508.0f
#define SIZE 37.0f
#define LINE 43.0f
#define ICON 44.0f
#define ICON_SPACE 60.0f
#define TEXT_SIZE 27.0f
#define TEXT_LINE 37.0f
#define FILLING 1.4f
#define CALM_FILLING 0.3f
#define SHOE 236.0f
#define SHOE_TOP 176.0f
#define THING 196.0f
#define LIGHT 20.0f
#define GRIP 68.0f
#define BAR 60.0f
#define EMPTY 0.16f

typedef enum { PAGE_ASK, PAGE_WORK, PAGE_DONE, PAGE_FAILED, PAGE_REMOVE, PAGE_REMOVED } page_t;
typedef enum { ENTRY_FIRST = 1, ENTRY_FOLDER, ENTRY_DESKTOP, ENTRY_MENU, ENTRY_QUIT } entry_id_t;

static page_t page;
static float shown, passed;
static texture_t shoe, dot;
static bool pretends, quits_after, dragging, started;
static SDL_FPoint grip;
static SDL_AtomicInt picked_ready;
static char picked[1024];
static word_t failure;

bool front_start(void)
{
    picture_t pictures[] = {{"window.png", &shoe}, {"dot.png", &dot}};
    return pictures_load(pictures, SDL_arraysize(pictures));
}

static void open_page(page_t wanted)
{
    page = wanted;
    ui_focus(LIST_COLUMN, ENTRY_FIRST);
}

static void begin(setup_t *setup)
{
    pretends = setup->look == LOOK_MACOS;
    shown = setup->removes ? 1.0f : 0.0f;
    passed = 0.0f;
    if (!pretends && !(setup->removes ? install_remove(setup->plan.folder) : install_start(&setup->plan)))
        log_line("the work does not begin: %s", SDL_GetError());
    open_page(PAGE_WORK);
}

static void follow_work(setup_t *setup, float seconds, bool calm)
{
    float step = seconds / (calm ? CALM_FILLING : FILLING);
    install_state_t state = pretends ? INSTALL_DONE : install_state();
    float goal = state == INSTALL_DONE ? 1.0f : install_part();
    if (state == INSTALL_FAILED) {
        failure = install_error();
        install_forget();
        shown = setup->removes ? 1.0f : 0.0f;
        open_page(PAGE_FAILED);
        return;
    }
    if (setup->removes)
        shown = SDL_max(shown - step, 1.0f - goal);
    else
        shown = SDL_min(shown + step, goal);
    if (state != INSTALL_DONE || shown != (setup->removes ? 0.0f : 1.0f))
        return;
    if (!pretends)
        install_forget();
    open_page(setup->removes ? PAGE_REMOVED : PAGE_DONE);
    if (setup->updates_now)
        setup->quits = system_open(setup->plan.folder);
}

void front_update(setup_t *setup, float seconds, bool calm)
{
    if (!started) {
        shown = setup->removes || setup->updates ? 1.0f : 0.0f;
        open_page(setup->removes ? PAGE_REMOVE : PAGE_ASK);
        if (setup->removes_now || setup->updates_now)
            begin(setup);
        started = true;
    }
    passed += seconds;
    if (page == PAGE_WORK)
        follow_work(setup, seconds, calm);
    if (SDL_SetAtomicInt(&picked_ready, 0)) {
        const char *end = strrchr(picked, '\\');
        SDL_snprintf(setup->plan.folder, sizeof setup->plan.folder, "%s%s", picked, end && !strcmp(end + 1, PRODUCT) ? "" : "\\" PRODUCT);
    }
    if (quits_after && page != PAGE_WORK)
        setup->quits = true;
}

void front_ask_to_quit(setup_t *setup)
{
    if (page != PAGE_WORK || pretends) {
        setup->quits = true;
        return;
    }
    quits_after = true;
    install_stop();
}

static float soft(float value)
{
    value = SDL_clamp(value, 0.0f, 1.0f);
    return value * value * (3.0f - 2.0f * value);
}

static void title(word_t text)
{
    draw_fitting(FONT_TITLE, TITLE_SIZE, LEFT, parts_baseline(TITLE_TOP, TITLE_LINE, TITLE_SIZE), WIDTH, ALIGN_LEFT, parts_white, said(text));
}

static float paragraph(float top, word_t text)
{
    return top + draw_paragraph(FONT_TEXT, TEXT_SIZE, LEFT, parts_baseline(top, TEXT_LINE, TEXT_SIZE), WIDTH - 40.0f, TEXT_LINE, parts_text, said(text));
}

static bool action(int id, int place, icon_t icon, word_t text)
{
    float top = ACTIONS + (float)place * 72.0f;
    parts_icon(icon, LEFT, top + 6.0f, ICON, 0.78f + 0.22f * ui_warmth(id));
    return parts_entry(id, (SDL_FPoint){LEFT + ICON_SPACE, top}, WIDTH - ICON_SPACE, SIZE, LINE, said(text), NULL);
}

static void name_row(int id, float top, word_t name)
{
    float middle = top + ROW / 2.0f, warm = ui_warmth(id);
    parts_mark(LEFT - 6.0f, middle + 16.0f, draw_text_width(FONT_TEXT, ROW_SIZE, said(name)) + 40.0f, 17.0f, warm, 1.0f);
    draw_text(FONT_TEXT, ROW_SIZE, LEFT, middle + 10.0f, ALIGN_LEFT, draw_mix(parts_text, parts_white, warm), said(name));
}

static void toggle(int id, float top, word_t name, bool *flag)
{
    const float right = LEFT + WIDTH, middle = top + ROW / 2.0f;
    bool pressed = ui_item(id, (SDL_FRect){LEFT - 8.0f, top, WIDTH + 16.0f, ROW});
    if (ui_change(id) || pressed)
        *flag = !*flag;
    name_row(id, top, name);
    parts_arrow(right - VALUE_WIDTH + ARROW / 2.0f, middle, false, 0.62f + 0.38f * ui_warmth(id));
    parts_arrow(right - ARROW / 2.0f, middle, true, 0.62f + 0.38f * ui_warmth(id));
    draw_text(FONT_BOLD, ROW_SIZE, right - VALUE_WIDTH / 2.0f, middle + 10.0f, ALIGN_CENTER, parts_white, said(*flag ? TELL_ON : TELL_OFF));
}

static void SDLCALL take_picked(void *unused, const char *const *files, int filter)
{
    (void)unused;
    (void)filter;
    if (!files || !files[0])
        return;
    SDL_strlcpy(picked, files[0], sizeof picked);
    SDL_SetAtomicInt(&picked_ready, 1);
}

static const char *end_of(const char *path, float width)
{
    static char text[1100];
    const char *part = path;
    SDL_strlcpy(text, path, sizeof text);
    while (draw_text_width(FONT_TEXT, TEXT_SIZE, text) > width && (part = strchr(part + 1, '\\')) != NULL)
        SDL_snprintf(text, sizeof text, "\xE2\x80\xA6%s", part);
    return text;
}

static void draw_folder(setup_t *setup, float top)
{
    const float room = WIDTH - 180.0f;
    bool pressed = ui_item(ENTRY_FOLDER, (SDL_FRect){LEFT - 8.0f, top, WIDTH + 16.0f, ROW});
    name_row(ENTRY_FOLDER, top, TELL_WHERE);
    draw_fitting(FONT_TEXT, TEXT_SIZE, LEFT + WIDTH, top + ROW / 2.0f + 9.0f, room, ALIGN_RIGHT, setup->updates ? parts_quiet : parts_text, end_of(setup->plan.folder, room));
    if (pressed && !setup->updates && !options.seconds)
        SDL_ShowOpenFolderDialog(take_picked, NULL, SDL_GL_GetCurrentWindow(), NULL, false);
}

static void draw_ask(setup_t *setup)
{
    title(setup->updates ? TELL_UPDATE : TELL_INSTALL);
    draw_folder(setup, LIST_TOP);
    toggle(ENTRY_MENU, LIST_TOP + ROW, TELL_START_MENU, &setup->plan.menu);
    toggle(ENTRY_DESKTOP, LIST_TOP + ROW * 2.0f, TELL_DESKTOP, &setup->plan.desktop);
    if (action(ENTRY_FIRST, 0, ICON_DOWNLOAD, setup->updates ? TELL_UPDATE_NOW : TELL_INSTALL_NOW))
        begin(setup);
    if (action(ENTRY_QUIT, 1, ICON_QUIT, TELL_QUIT) || input.back)
        setup->quits = true;
}

static void draw_thing(const texture_t *texture, SDL_FPoint middle, float size, float opacity)
{
    draw_picture(texture, (SDL_FRect){middle.x - size / 2.0f, middle.y - size / 2.0f, size, size}, (SDL_FColor){1, 1, 1, opacity});
}

static void draw_drag(setup_t *setup)
{
    const SDL_FPoint from = {PANEL, SHOE_TOP + SHOE / 2.0f}, to = {LEFT + WIDTH / 2.0f, from.y + 24.0f};
    SDL_FRect source = {from.x - SHOE / 2.0f, SHOE_TOP, SHOE, SHOE}, target = {to.x - THING / 2.0f, to.y - THING / 2.0f, THING, THING};
    SDL_FPoint at = from;
    if (input.device == DEVICE_MOUSE && input.clicked && ui_over(source)) {
        dragging = true;
        grip = (SDL_FPoint){input.pointer.x - from.x, input.pointer.y - from.y};
        input.clicked = false;
    }
    bool over = dragging && ui_over(target), dropped = dragging && !input.held;
    if (dragging)
        at = (SDL_FPoint){input.pointer.x - grip.x, input.pointer.y - grip.y};
    dragging = dragging && input.held;
    ui_item(ENTRY_FIRST, (SDL_FRect){0, 0, 0, 0});
    title(TELL_INSTALL);
    parts_icon(ICON_FOLDER, target.x - (over ? 8.0f : 0.0f), target.y - (over ? 8.0f : 0.0f), THING + (over ? 16.0f : 0.0f), 1.0f);
    for (int i = 0; i < 3; i++)
        parts_arrow(LEFT + 70.0f + (float)i * 24.0f, from.y, true, 0.25f + 0.55f * soft(1.0f - SDL_fabsf(SDL_fmodf(passed * 0.9f, 1.6f) - 0.35f - (float)i * 0.25f) * 3.0f));
    draw_text(FONT_BOLD, ROW_SIZE, to.x, target.y + THING + 40.0f, ALIGN_CENTER, parts_white, said(TELL_APPLICATIONS));
    draw_text(FONT_TEXT, TEXT_SIZE, LEFT, ACTIONS + 66.0f, ALIGN_LEFT, parts_text, said(TELL_DRAG));
    draw_text(FONT_TEXT, TEXT_SIZE, LEFT, ACTIONS + 66.0f + TEXT_LINE, ALIGN_LEFT, parts_quiet, said(TELL_DRAG_KEY));
    draw_thing(&shoe, at, SHOE * (dragging ? 1.05f : 1.0f), 1.0f);
    if ((dropped && over) || input.confirm)
        begin(setup);
    if (input.back)
        setup->quits = true;
}

static void draw_work(setup_t *setup)
{
    char text[32];
    float part = setup->removes ? 1.0f - shown : shown;
    title(setup->removes ? TELL_REMOVING : TELL_WORKING);
    SDL_snprintf(text, sizeof text, "%d %%", (int)(part * 100.0f + 0.5f));
    draw_text(FONT_TITLE, 92.0f, LEFT, LIST_TOP + 100.0f, ALIGN_LEFT, parts_white, text);
    parts_mark(LEFT - 4.0f, LIST_TOP + 128.0f, WIDTH, 38.0f, 1.0f, 0.18f);
    parts_mark(LEFT - 4.0f, LIST_TOP + 128.0f, WIDTH, 38.0f, part, 1.0f);
    if (!setup->removes && (action(ENTRY_QUIT, 1, ICON_QUIT, TELL_STOP) || input.back))
        install_stop();
}

static void draw_end_page(setup_t *setup)
{
    bool removed = page == PAGE_REMOVED, opens = !removed && !pretends;
    title(removed ? TELL_REMOVED : TELL_READY);
    paragraph(LIST_TOP, pretends ? TELL_COMING : removed ? TELL_REMOVED_WHAT : TELL_READY_WHAT);
    if (opens && action(ENTRY_FIRST, 0, ICON_PLAY, TELL_OPEN)) {
        system_open(setup->plan.folder);
        setup->quits = true;
    }
    if (action(opens ? ENTRY_QUIT : ENTRY_FIRST, 1, ICON_QUIT, TELL_CLOSE) || input.back)
        setup->quits = true;
}

static void draw_failed(setup_t *setup)
{
    title(failure == TELL_STOPPED ? TELL_INSTALL : TELL_FAILED);
    paragraph(LIST_TOP, failure);
    if (action(ENTRY_FIRST, 0, ICON_DOWNLOAD, TELL_AGAIN))
        open_page(setup->removes ? PAGE_REMOVE : PAGE_ASK);
    if (action(ENTRY_QUIT, 1, ICON_QUIT, TELL_QUIT) || input.back)
        setup->quits = true;
}

static void draw_remove(setup_t *setup)
{
    title(TELL_REMOVE);
    paragraph(LIST_TOP, TELL_REMOVE_WHAT);
    if (action(ENTRY_FIRST, 0, ICON_DISC, TELL_KEEP) || input.back)
        setup->quits = true;
    if (!action(ENTRY_QUIT, 1, ICON_QUIT, TELL_REMOVE_YES))
        return;
    if (options.seconds)
        begin(setup);
    else
        setup->quits = system_remove_later(setup->plan.folder);
}

bool front_over_buttons(look_t look, float x)
{
    return look == LOOK_MACOS ? x < 130.0f : x > STAGE_WIDTH - GRIP * 2.0f;
}

static bool pressed_at(SDL_FRect area)
{
    bool pressed = input.device == DEVICE_MOUSE && input.clicked && ui_over(area);
    if (pressed)
        input.clicked = false;
    return pressed;
}

static void draw_lights(setup_t *setup)
{
    static const char *const colors[] = {"#ff5f57", "#febc2e", "#28c840"};
    for (int i = 0; i < 3; i++) {
        SDL_FRect light = {26.0f + (float)i * 32.0f, 24.0f, LIGHT, LIGHT};
        draw_picture(&dot, (SDL_FRect){light.x - 1.0f, light.y - 1.0f, LIGHT + 2.0f, LIGHT + 2.0f}, (SDL_FColor){0, 0, 0, 0.35f});
        draw_picture(&dot, light, draw_color(colors[i], 1.0f));
        light = (SDL_FRect){light.x - 4.0f, light.y - 6.0f, LIGHT + 8.0f, LIGHT + 12.0f};
        if (pressed_at(light) && i == 0)
            front_ask_to_quit(setup);
        else if (i == 1 && input.clicked && ui_over(light))
            setup->wants_smaller = true;
    }
}

static void draw_buttons(setup_t *setup)
{
    const SDL_FRect smaller = {STAGE_WIDTH - GRIP * 2.0f, 0, GRIP, BAR}, close = {STAGE_WIDTH - GRIP, 0, GRIP, BAR};
    const bool mouse = input.device == DEVICE_MOUSE;
    draw_box((SDL_FRect){smaller.x + 24.0f, 30.0f, 20.0f, 3.0f}, (SDL_FColor){1, 1, 1, mouse && ui_over(smaller) ? 1.0f : 0.6f});
    parts_icon(ICON_QUIT, close.x + 22.0f, 19.0f, 24.0f, mouse && ui_over(close) ? 1.0f : 0.7f);
    if (pressed_at(smaller))
        setup->wants_smaller = true;
    if (pressed_at(close))
        front_ask_to_quit(setup);
}

static void draw_shoe(const setup_t *setup)
{
    const float full = 0.06f + 0.94f * soft(shown), left = PANEL - SHOE / 2.0f;
    if (setup->look != LOOK_MACOS || page != PAGE_ASK) {
        draw_thing(&shoe, (SDL_FPoint){PANEL, SHOE_TOP + SHOE / 2.0f}, SHOE, page == PAGE_ASK ? 1.0f : EMPTY);
        if (page != PAGE_ASK)
            draw_part(&shoe, (SDL_FRect){left, SHOE_TOP + SHOE * (1.0f - full), SHOE, SHOE * full}, (SDL_FRect){0, 1.0f - full, 1, full}, parts_white);
    }
    draw_text(FONT_TITLE, 42.0f, PANEL, SHOE_TOP + SHOE + 84.0f, ALIGN_CENTER, parts_white, "Season Riders");
    draw_text(FONT_BOLD, 27.0f, PANEL, SHOE_TOP + SHOE + 120.0f, ALIGN_CENTER, parts_quiet, "Recompiled");
}

void front_draw(setup_t *setup)
{
    draw_fade(1.0f);
    parts_stroke(draw_color("#6f9be8", 1.0f));
    if (setup->look == LOOK_MACOS)
        draw_lights(setup);
    else
        draw_buttons(setup);
    draw_shoe(setup);
    switch (page) {
    case PAGE_ASK: setup->look == LOOK_MACOS ? draw_drag(setup) : draw_ask(setup); break;
    case PAGE_WORK: draw_work(setup); break;
    case PAGE_DONE: case PAGE_REMOVED: draw_end_page(setup); break;
    case PAGE_FAILED: draw_failed(setup); break;
    case PAGE_REMOVE: draw_remove(setup); break;
    }
}
