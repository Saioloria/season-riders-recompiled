#include "front.h"

#include <string.h>
#include <time.h>

#include "games.h"
#include "log.h"
#include "options.h"
#include "parts.h"
#include "phrases.h"
#include "pictures.h"
#include "preferences.h"
#include "scene.h"
#include "system.h"
#include "ui.h"

#define LEFT 912.0f
#define WIDTH 336.0f
#define TITLE_TOP 190.0f
#define TITLE_SIZE 46.0f
#define TITLE_LINE 52.0f
#define LIST_TOP 270.0f
#define SIZE 31.0f
#define LINE 36.0f
#define SMALL_SIZE 23.0f
#define SMALL_LINE 27.0f
#define ICON_SPACE 42.0f
#define TEXT_SIZE 18.0f
#define TEXT_LINE 25.0f
#define PAINTING 4.8f
#define CALM_PAINTING 0.4f
#define THING 118.0f
#define THING_TOP 336.0f
#define LIGHT 13.0f
#define GRIP 46.0f
#define LOGO (SDL_FRect){LEFT - 3.0f, 64.0f, 296.0f, 58.0f}

typedef enum { PAGE_ASK, PAGE_WORK, PAGE_DONE, PAGE_FAILED, PAGE_REMOVE, PAGE_REMOVED } page_t;
typedef enum { ENTRY_FIRST = 1, ENTRY_FOLDER, ENTRY_DESKTOP, ENTRY_MENU, ENTRY_QUIT, ENTRY_SMALLER, ENTRY_CLOSE } entry_id_t;

static page_t page;
static float shown, passed, parts[GAMES];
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

static int season_of_today(void)
{
    static const int seasons[] = {1, 1, 2, 2, 2, 3, 3, 3, 0, 0, 0, 1};
    time_t now = time(NULL);
    struct tm today;
    return localtime_s(&today, &now) ? 0 : seasons[today.tm_mon];
}

static void open_page(page_t wanted)
{
    page = wanted;
    ui_focus(LIST_COLUMN, ENTRY_FIRST);
}

static void begin(setup_t *setup)
{
    pretends = setup->look != LOOK_WINDOWS;
    shown = setup->removes ? 1.0f : 0.0f;
    passed = 0.0f;
    if (!pretends && !(setup->removes ? install_remove(setup->plan.folder) : install_start(&setup->plan)))
        log_line("the work does not begin: %s", SDL_GetError());
    open_page(PAGE_WORK);
}

static void follow_work(setup_t *setup, float seconds, bool calm)
{
    float step = seconds / (calm ? CALM_PAINTING : PAINTING);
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
}

void front_update(setup_t *setup, float seconds, bool calm)
{
    if (!started) {
        shown = setup->removes ? 1.0f : 0.0f;
        open_page(setup->removes ? PAGE_REMOVE : PAGE_ASK);
        if (setup->removes_now)
            begin(setup);
        started = true;
    }
    passed += seconds;
    if (page == PAGE_WORK)
        follow_work(setup, seconds, calm);
    for (int i = 0; i < GAMES; i++)
        parts[i] = SDL_clamp(shown * GAMES - (float)i, 0.0f, 1.0f);
    preferences.game = page == PAGE_WORK ? SDL_clamp((int)(shown * GAMES), 0, GAMES - 1) : season_of_today();
    scene_preview(parts);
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

static void title(const char *text)
{
    draw_fitting(FONT_TITLE, TITLE_SIZE, LEFT, parts_baseline(TITLE_TOP, TITLE_LINE, TITLE_SIZE), WIDTH, ALIGN_LEFT, parts_white, text);
}

static float paragraph(float top, const char *text)
{
    return top + draw_paragraph(FONT_TEXT, TEXT_SIZE, LEFT, parts_baseline(top, TEXT_LINE, TEXT_SIZE), WIDTH, TEXT_LINE, parts_quiet, text) + 12.0f;
}

static bool large(int id, float *top, icon_t icon, word_t text)
{
    parts_icon(icon, LEFT - 3.0f, *top + 9.0f, 32.0f, 0.78f + 0.22f * ui_warmth(id));
    bool pressed = parts_entry(id, (SDL_FPoint){LEFT + ICON_SPACE, *top}, WIDTH - ICON_SPACE, SIZE, LINE, tell(text), NULL);
    *top += 54.0f;
    return pressed;
}

static bool small(int id, float *top, const char *text)
{
    bool pressed = parts_entry(id, (SDL_FPoint){LEFT + ICON_SPACE, *top}, WIDTH - ICON_SPACE, SMALL_SIZE, SMALL_LINE, text, NULL);
    *top += 40.0f;
    return pressed;
}

static bool toggle(int id, float *top, word_t name, bool *flag)
{
    char text[128];
    SDL_snprintf(text, sizeof text, "%s: %s", tell(name), tell(*flag ? TELL_ON : TELL_OFF));
    if (!small(id, top, text) && !ui_change(id))
        return false;
    *flag = !*flag;
    return true;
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

static const char *end_of(const char *path)
{
    static char text[1100];
    const char *part = path;
    SDL_strlcpy(text, path, sizeof text);
    while (draw_text_width(FONT_TEXT, 15.0f, text) > WIDTH - ICON_SPACE && (part = strchr(part + 1, '\\')) != NULL)
        SDL_snprintf(text, sizeof text, "\xE2\x80\xA6%s", part);
    return text;
}

static void draw_folder(setup_t *setup, float *top)
{
    float line = *top + 7.0f + SMALL_LINE + 9.0f;
    bool pressed = small(ENTRY_FOLDER, top, tell(TELL_WHERE));
    draw_fitting(FONT_TEXT, 15.0f, LEFT + ICON_SPACE, parts_baseline(line - 4.0f, 19.0f, 15.0f), WIDTH - ICON_SPACE, ALIGN_LEFT, parts_quiet,
                 setup->look == LOOK_LINUX ? "~/.local/share/season-riders" : end_of(setup->plan.folder));
    *top += 24.0f;
    if (pressed && setup->look == LOOK_WINDOWS && !setup->updates && !options.seconds)
        SDL_ShowOpenFolderDialog(take_picked, NULL, SDL_GetWindowFromID(1), NULL, false);
}

static void draw_ask(setup_t *setup)
{
    float top = TITLE_TOP + 8.0f;
    if (large(ENTRY_FIRST, &top, ICON_DOWNLOAD, setup->updates ? TELL_UPDATE : TELL_INSTALL))
        begin(setup);
    draw_folder(setup, &top);
    toggle(ENTRY_MENU, &top, setup->look == LOOK_LINUX ? TELL_APP_MENU : TELL_START_MENU, &setup->plan.menu);
    if (setup->look == LOOK_WINDOWS)
        toggle(ENTRY_DESKTOP, &top, TELL_DESKTOP, &setup->plan.desktop);
    top += 10.0f;
    if (large(ENTRY_QUIT, &top, ICON_QUIT, TELL_QUIT) || input.back)
        setup->quits = true;
}

static void draw_thing(const texture_t *texture, SDL_FPoint middle, float size, float opacity)
{
    draw_picture(texture, (SDL_FRect){middle.x - size / 2.0f, middle.y - size / 2.0f, size, size}, (SDL_FColor){1, 1, 1, opacity});
}

static float soft(float value)
{
    value = SDL_clamp(value, 0.0f, 1.0f);
    return value * value * (3.0f - 2.0f * value);
}

static void draw_drag(setup_t *setup)
{
    const SDL_FPoint from = {LEFT + THING / 2.0f, THING_TOP + THING / 2.0f}, to = {LEFT + WIDTH - THING / 2.0f, from.y};
    SDL_FRect source = {from.x - THING / 2.0f, THING_TOP, THING, THING}, target = {to.x - THING / 2.0f, THING_TOP, THING, THING};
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
    draw_paragraph(FONT_BOLD, 27.0f, LEFT, parts_baseline(TITLE_TOP + 6.0f, 33.0f, 27.0f), WIDTH, 33.0f, parts_white, tell(TELL_DRAG));
    parts_icon(ICON_FOLDER, target.x - (over ? 6.0f : 0.0f), target.y - (over ? 6.0f : 0.0f), THING + (over ? 12.0f : 0.0f), 1.0f);
    for (int i = 0; i < 3; i++)
        parts_arrow((from.x + to.x) / 2.0f + (float)(i - 1) * 15.0f, from.y, true, 0.25f + 0.55f * soft(1.0f - SDL_fabsf(SDL_fmodf(passed * 0.9f, 1.6f) - 0.35f - (float)i * 0.25f) * 3.0f));
    draw_text(FONT_BOLD, 18.0f, from.x, THING_TOP + THING + 26.0f, ALIGN_CENTER, parts_text, "Season Riders");
    draw_text(FONT_BOLD, 18.0f, to.x, THING_TOP + THING + 26.0f, ALIGN_CENTER, parts_text, tell(TELL_APPLICATIONS));
    draw_text(FONT_TEXT, TEXT_SIZE, LEFT, THING_TOP + THING + 84.0f, ALIGN_LEFT, parts_quiet, tell(TELL_DRAG_KEY));
    draw_thing(&shoe, at, THING * (dragging ? 1.06f : 1.0f), 1.0f);
    if ((dropped && over) || input.confirm)
        begin(setup);
    if (input.back)
        setup->quits = true;
}

static void draw_work(setup_t *setup)
{
    char text[32];
    float top = LIST_TOP;
    title(tell(TELL_WORKING));
    SDL_snprintf(text, sizeof text, "%d %%", (int)((setup->removes ? 1.0f - shown : shown) * 100.0f + 0.5f));
    draw_text(FONT_BOLD, 40.0f, LEFT, parts_baseline(top, 52.0f, 40.0f), ALIGN_LEFT, scene_color(preferences.game), text);
    top += 82.0f;
    if (!setup->removes && (large(ENTRY_QUIT, &top, ICON_QUIT, TELL_STOP) || input.back))
        install_stop();
}

static void draw_end_page(setup_t *setup)
{
    float top = LIST_TOP;
    bool removed = page == PAGE_REMOVED;
    title(tell(removed ? TELL_REMOVED : TELL_READY));
    top = paragraph(top, tell(pretends ? TELL_COMING : removed ? TELL_REMOVED_WHAT : TELL_READY_WHAT)) + 6.0f;
    if (!removed && !pretends && large(ENTRY_FIRST, &top, ICON_PLAY, TELL_OPEN)) {
        system_open(setup->plan.folder);
        setup->quits = true;
    }
    if (large(removed || pretends ? ENTRY_FIRST : ENTRY_QUIT, &top, ICON_QUIT, TELL_CLOSE) || input.back)
        setup->quits = true;
}

static void draw_failed(setup_t *setup)
{
    title(tell(failure == TELL_STOPPED ? TELL_INSTALL : TELL_FAILED));
    float top = paragraph(LIST_TOP, tell(failure)) + 6.0f;
    if (large(ENTRY_FIRST, &top, ICON_DOWNLOAD, TELL_AGAIN))
        open_page(setup->removes ? PAGE_REMOVE : PAGE_ASK);
    if (large(ENTRY_QUIT, &top, ICON_QUIT, TELL_QUIT) || input.back)
        setup->quits = true;
}

static void draw_remove(setup_t *setup)
{
    title(tell(TELL_REMOVE));
    float top = paragraph(LIST_TOP, tell(TELL_REMOVE_WHAT)) + 6.0f;
    if (large(ENTRY_FIRST, &top, ICON_DISC, TELL_KEEP) || input.back)
        setup->quits = true;
    if (!large(ENTRY_QUIT, &top, ICON_QUIT, TELL_REMOVE_YES))
        return;
    if (options.seconds)
        begin(setup);
    else
        setup->quits = system_remove_later(setup->plan.folder);
}

bool front_over_buttons(look_t look, float x)
{
    return look == LOOK_MACOS ? x < 90.0f : x > STAGE_WIDTH - GRIP * 2.0f;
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
        SDL_FRect light = {20.0f + (float)i * 21.0f, 17.0f, LIGHT, LIGHT};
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
    const SDL_FRect smaller = {STAGE_WIDTH - GRIP * 2.0f, 0, GRIP, 38.0f}, close = {STAGE_WIDTH - GRIP, 0, GRIP, 38.0f};
    const bool mouse = input.device == DEVICE_MOUSE;
    draw_box((SDL_FRect){smaller.x + 16.0f, 19.0f, 14.0f, 2.0f}, (SDL_FColor){1, 1, 1, mouse && ui_over(smaller) ? 1.0f : 0.6f});
    parts_icon(ICON_QUIT, close.x + 15.0f, 11.5f, 16.0f, mouse && ui_over(close) ? 1.0f : 0.7f);
    if (pressed_at(smaller))
        setup->wants_smaller = true;
    if (pressed_at(close))
        front_ask_to_quit(setup);
}

void front_draw(setup_t *setup)
{
    draw_fade(1.0f);
    parts_stroke(scene_color(preferences.game));
    if (setup->look == LOOK_MACOS)
        draw_lights(setup);
    else
        draw_buttons(setup);
    parts_logo(LOGO);
    switch (page) {
    case PAGE_ASK: setup->look == LOOK_MACOS ? draw_drag(setup) : draw_ask(setup); break;
    case PAGE_WORK: draw_work(setup); break;
    case PAGE_DONE: case PAGE_REMOVED: draw_end_page(setup); break;
    case PAGE_FAILED: draw_failed(setup); break;
    case PAGE_REMOVE: draw_remove(setup); break;
    }
}
