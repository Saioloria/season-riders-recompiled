#include "trial_page.h"

#include "draw.h"
#include "gamepad.h"
#include "games.h"
#include "log.h"
#include "menu.h"
#include "options.h"
#include "parts.h"
#include "phrases.h"
#include "preferences.h"
#include "rides.h"
#include "scene.h"
#include "spacing.h"
#include "trial.h"
#include "ui.h"
#include "work.h"

#define OLD_ROWS 768
#define FIRST_ID 480
#define CANCEL_ID (FIRST_ID + WAYS)
#define TAKE_ID (FIRST_ID + WAYS + 1)
#define FILM_MOST 96
#define FILM_AT_ONCE 2
#define FILM_RATE 24.0f
#define WAITS 1500
#define LEFT 100.0f
#define TOP 40.0f
#define WIDTH 1080.0f
#define HEIGHT 640.0f
#define EDGE 44.0f
#define TITLE_SIZE 36.0f
#define TITLE_LINE 44.0f
#define READ_SIZE 20.0f
#define ROW_SIZE 20.0f
#define BUTTON_SIZE 26.0f
#define BUTTON_PICTURE 28.0f
#define ROW_STEP 40.0f
#define ROWS 9
#define VALUE_ROOM 86.0f
#define FILM_WIDTH 480.0f
#define LIST_LEFT (LEFT + EDGE + FILM_WIDTH + 44.0f)
#define LIST_RIGHT (LEFT + WIDTH - EDGE)
#define VIEW_WIDTH (WIDTH - EDGE * 2.0f)
#define VIEW_HEIGHT 372.0f
#define VIEW_TOP (TOP + 96.0f)
#define CELL_GAP 24.0f
#define CELL_WIDTH ((VIEW_WIDTH - CELL_GAP * 2.0f) / 3.0f)
#define CELL_TOP (VIEW_TOP + VIEW_HEIGHT + 20.0f)
#define CELL_HEIGHT 76.0f
#define STICK_SPEED 0.7f
#define KEY_STEP 0.1f
#define FOLLOWS 14.0f
#define LABEL_ASIDE 14.0f
#define VIEW_FROM 0.245f
#define VIEW_TO 0.75f

typedef enum { VIEW_NOTHING, VIEW_MEASURES, VIEW_COMPARES } view_t;

static view_t view;
static texture_t film[FILM_MOST], pictures[WAYS];
static int film_loaded;
static float played, at = 0.5f, goal = 0.5f;
static bool drags, tried, leftover, tests, rides, stands;
static play_way_t chosen;
static SDL_Window *shown_on;

bool trial_page_is_open(void)
{
    return view != VIEW_NOTHING;
}

bool trial_page_measures(void)
{
    return view == VIEW_MEASURES;
}

static int game_to_measure(void)
{
    if (games[preferences.game].state == GAME_PLAYABLE && !games[preferences.game].outdated)
        return preferences.game;
    for (int i = 0; i < GAMES; i++)
        if (games[i].state == GAME_PLAYABLE && !games[i].outdated)
            return i;
    return -1;
}

bool trial_page_can_measure(void)
{
    return work.state != WORK_RUNNING && game_to_measure() >= 0;
}

bool trial_page_can_show(void)
{
    return settings.measured && trial_is_kept();
}

static bool load_picture(texture_t *texture, const char *path)
{
    SDL_Surface *read = SDL_LoadBMP(path), *surface = read ? SDL_ConvertSurface(read, SDL_PIXELFORMAT_ABGR8888) : NULL;
    if (surface) {
        for (int y = 0; y < surface->h; y++) {
            Uint8 *row = (Uint8 *)surface->pixels + y * surface->pitch;
            for (int x = 0; x < surface->w; x++)
                row[x * 4 + 3] = 255;
        }
        gl_upload(texture, surface, false);
    } else {
        log_line("no picture %s: %s", path, SDL_GetError());
    }
    SDL_DestroySurface(surface);
    SDL_DestroySurface(read);
    return surface != NULL;
}

static void forget_pictures(void)
{
    for (int i = 0; i < FILM_MOST; i++)
        gl_forget(&film[i]);
    for (int i = 0; i < WAYS; i++)
        gl_forget(&pictures[i]);
    rides_close();
    rides = false;
    film_loaded = 0;
    played = 0.0f;
}

static void close_page(void)
{
    view = VIEW_NOTHING;
    drags = false;
    leftover = true;
    ui_activate(menu_page() == PAGE_SETTINGS ? LIST_ROWS : LIST_COLUMN);
}

static bool has_way(play_way_t way)
{
    return pictures[way].id || rides_picture(way)->id;
}

static bool open_rides(void)
{
    bool all = true;
    for (int i = 0; i < WAYS; i++)
        if (trial.ways[i].known)
            all &= trial.ways[i].ride[0] && rides_open((play_way_t)i, trial.ways[i].ride, trial.ways[i].pictures, trial.ways[i].pictures_a_second);
    if (!all)
        rides_close();
    return all;
}

static void compare(void)
{
    bool all = rides = open_rides();
    for (int i = 0; i < WAYS && !rides; i++)
        if (trial.ways[i].known && trial.ways[i].view[0])
            all &= load_picture(&pictures[i], trial.ways[i].view);
    if (!has_way(WAY_ORIGINAL) || !has_way(WAY_NOSTALGIA)) {
        close_page();
        return;
    }
    log_line("the ways to play can be compared%s", all ? "" : ", without the rides");
    view = VIEW_COMPARES;
    at = goal = 0.5f;
    chosen = settings.measured ? settings_way() : trial_recommended();
    ui_activate(LIST_BOX);
    ui_focus(LIST_BOX, FIRST_ID + (int)chosen);
}

void trial_page_measure(void)
{
    int width = 1920, height = 1080, game = game_to_measure();
    if (view != VIEW_NOTHING || !trial_page_can_measure())
        return;
    const SDL_DisplayMode *mode = shown_on ? SDL_GetDesktopDisplayMode(SDL_GetDisplayForWindow(shown_on)) : NULL;
    if (mode) {
        width = (int)((float)mode->w * mode->pixel_density + 0.5f);
        height = (int)((float)mode->h * mode->pixel_density + 0.5f);
    }
    tried = true;
    forget_pictures();
    if (!trial_start(game, width, height)) {
        menu_say(phrase(SAY_MEASURE_FAILED), "");
        return;
    }
    view = VIEW_MEASURES;
    ui_activate(LIST_BOX);
    ui_focus(LIST_BOX, CANCEL_ID);
}

void trial_page_show(void)
{
    if (view == VIEW_NOTHING && trial_load())
        compare();
}

void trial_page_test(void)
{
    tests = true;
}

static void load_film(void)
{
    char path[1100];
    int count = SDL_min(trial.film_count, FILM_MOST);
    for (int i = 0; i < FILM_AT_ONCE && film_loaded < count; i++) {
        SDL_snprintf(path, sizeof path, "%s%02d.bmp", trial.film, film_loaded);
        if (!load_picture(&film[film_loaded], path)) {
            trial.film_count = film_loaded;
            return;
        }
        SDL_RemovePath(path);
        film_loaded++;
    }
}

void trial_page_update(SDL_Window *window, bool calm)
{
    static Uint64 since;
    static bool begun;
    shown_on = window;
    trial_update();
    if (leftover)
        forget_pictures();
    leftover = false;
    if (calm)
        at = goal;
    if (view == VIEW_COMPARES && !begun)
        stands = calm;
    begun = view == VIEW_COMPARES;
    if (view == VIEW_MEASURES) {
        load_film();
        if (trial.state == TRIAL_DONE) {
            forget_pictures();
            compare();
        } else if (trial.state != TRIAL_RUNS) {
            close_page();
            menu_say(phrase(SAY_MEASURE_FAILED), "");
        }
        return;
    }
    bool wanted = (!options.seconds || tests) && !tried && !settings.measured && !preferences.original && view == VIEW_NOTHING && menu_page() == PAGE_MAIN && trial_page_can_measure();
    since = !wanted ? 0 : since ? since : SDL_GetTicks();
    if (wanted && SDL_GetTicks() - since > WAITS)
        trial_page_measure();
}

static void draw_ground(phrase_t title)
{
    draw_box((SDL_FRect){-STAGE_WIDTH, -STAGE_HEIGHT, STAGE_WIDTH * 3.0f, STAGE_HEIGHT * 3.0f}, (SDL_FColor){0, 0, 0, 0.62f});
    draw_box((SDL_FRect){LEFT, TOP, WIDTH, HEIGHT}, draw_color("#151a2c", 1.0f));
    draw_text(FONT_TITLE, TITLE_SIZE, LEFT + EDGE, parts_baseline(TOP + 28.0f, TITLE_LINE, TITLE_SIZE), ALIGN_LEFT, parts_white, phrase(title));
}

static SDL_FRect cut_to(const texture_t *texture, SDL_FRect area)
{
    float wanted = area.w / area.h, has = (float)texture->width / (float)SDL_max(texture->height, 1);
    if (has > wanted)
        return (SDL_FRect){(1.0f - wanted / has) / 2.0f, 0.0f, wanted / has, 1.0f};
    return (SDL_FRect){0.0f, (1.0f - has / wanted) / 2.0f, 1.0f, has / wanted};
}

static SDL_FRect without_edges(const texture_t *texture, SDL_FRect area)
{
    float width = (VIEW_TO - VIEW_FROM) * (area.w / area.h) * (float)texture->height / (float)SDL_max(texture->width, 1), high = VIEW_TO - VIEW_FROM;
    if (width > 1.0f) {
        high /= width;
        width = 1.0f;
    }
    return (SDL_FRect){(1.0f - width) / 2.0f, VIEW_FROM, width, high};
}

static void draw_film(float seconds)
{
    const SDL_FRect area = {LEFT + EDGE, TOP + 96.0f, FILM_WIDTH, FILM_WIDTH * 9.0f / 16.0f};
    draw_box(area, draw_color("#0b0e18", 1.0f));
    if (film_loaded < 2) {
        float x = area.x + area.w / 2.0f, y = area.y + area.h / 2.0f;
        played += seconds;
        draw_text(FONT_TITLE, 34.0f, x, y, ALIGN_CENTER, parts_white, games[trial.game].name);
        for (int i = 0; i < 3; i++)
            draw_box((SDL_FRect){x - 27.0f + 22.0f * (float)i, y + 26.0f, 10.0f, 10.0f}, (SDL_FColor){1, 1, 1, (int)(played * 2.5f) % 3 == i ? 1.0f : 0.25f});
        return;
    }
    played += seconds * FILM_RATE;
    int turn = (film_loaded - 1) * 2, number = (int)played % turn;
    if (number >= film_loaded)
        number = turn - number;
    draw_part(&film[number], area, cut_to(&film[number], area), parts_white);
}

static const char *times_text(char *text, size_t size, float scale)
{
    return settings_times(text, size, scale, phrases_speech == SPEECH_GERMAN);
}

static void draw_row(float top, bool done, const char *text, const char *value)
{
    float baseline = parts_baseline(top, ROW_STEP, ROW_SIZE);
    if (done)
        parts_icon(ICON_TICK, LIST_LEFT, top + 9.0f, 22.0f, 1.0f);
    else
        parts_knob(LIST_LEFT + 11.0f, top + ROW_STEP / 2.0f);
    draw_fitting(FONT_BOLD, ROW_SIZE, LIST_LEFT + 33.0f, baseline, LIST_RIGHT - LIST_LEFT - 33.0f - (value[0] ? VALUE_ROOM : 0.0f), ALIGN_LEFT, done ? parts_text : parts_white, text);
    if (value[0])
        draw_text(FONT_TEXT, ROW_SIZE, LIST_RIGHT, baseline, ALIGN_RIGHT, done ? parts_white : parts_quiet, value);
}

static phrase_t way_phrase(play_way_t way)
{
    static const phrase_t names[WAYS] = {SAY_ORIGINAL_NAME, SAY_ORIGINAL_PLUS, SAY_REMASTERED};
    return names[way];
}

static void draw_steps(void)
{
    char text[96], value[32], times[16];
    float top = TOP + 96.0f;
    const bool loaded = trial.film_count > 0;
    const int first = SDL_max(trial.step_count - (ROWS - 2), 0);
    SDL_snprintf(text, sizeof text, phrase(SAY_MEASURE_LOADS), games[trial.game].name);
    draw_row(top, loaded, text, "");
    if (!loaded)
        return;
    const way_result_t *old = &trial.ways[WAY_ORIGINAL];
    value[0] = 0;
    if (old->known)
        SDL_snprintf(value, sizeof value, "%d FPS", old->reach);
    draw_row(top += ROW_STEP, old->known, phrase(SAY_ORIGINAL_NAME), value);
    for (int i = first; i < trial.step_count; i++) {
        const trial_step_t *step = &trial.steps[i];
        times_text(times, sizeof times, (float)SDL_atoi(step->resolution) / 100.0f);
        SDL_snprintf(text, sizeof text, phrase(SAY_STEP), phrase(way_phrase(step->way)), times, SDL_strcmp(step->edges, "off") ? step->edges : phrase(SAY_OFF));
        value[0] = 0;
        if (step->done)
            SDL_snprintf(value, sizeof value, "%d FPS", step->frames);
        draw_row(top += ROW_STEP, step->done, text, value);
    }
    int known = 0;
    for (int i = 0; i < WAYS; i++)
        known += trial.ways[i].known;
    if (!trial.rides)
        return;
    SDL_snprintf(value, sizeof value, phrase(SAY_RIDES_OF), SDL_min(trial.rides, known), known);
    draw_row(top + ROW_STEP, false, phrase(SAY_RIDES), value);
}

static bool draw_button(int id, float x, float y, float width, phrase_t text, const char *key, const char *button)
{
    const float size = BUTTON_SIZE, line = 34.0f;
    bool pressed = parts_entry(id, (SDL_FPoint){x, y}, width, size, line, phrase(text), NULL);
    if (key)
        parts_prompt(key, button, x + draw_text_width(FONT_BOLD, size, phrase(text)) + PICTURE_BEHIND(BUTTON_PICTURE) + SLIDE * ui_warmth(id), y + 7.0f + line / 2.0f, BUTTON_PICTURE);
    return pressed;
}

static void draw_measuring(float seconds)
{
    const float below = TOP + 96.0f + FILM_WIDTH * 9.0f / 16.0f + READ_SIZE;
    draw_ground(SAY_MEASURE_TITLE);
    draw_film(seconds);
    draw_paragraph(FONT_TEXT, READ_SIZE, LEFT + EDGE, parts_baseline(below, READ_SIZE * LINE_HEIGHT, READ_SIZE), FILM_WIDTH, READ_SIZE * LINE_HEIGHT, parts_text, phrase(SAY_MEASURE_WHAT));
    draw_steps();
    ui_list(LIST_BOX, (SDL_FRect){0, 0, STAGE_WIDTH, STAGE_HEIGHT}, false);
    ui_list_end(0.0f);
    bool pressed = draw_button(CANCEL_ID, LEFT + EDGE, TOP + HEIGHT - 72.0f, 260.0f, SAY_MEASURE_LATER, "key_escape", "east");
    ui_end();
    if (pressed || input.back) {
        trial_stop();
        close_page();
    }
}

static void move_line(SDL_FRect area, float seconds)
{
    float x, y;
    gamepad_stick(true, &x, &y);
    if (ui_over(area) && input.clicked) {
        drags = true;
        input.clicked = false;
    }
    drags &= input.held;
    if (drags)
        at = goal = (input.pointer.x - area.x) / area.w;
    goal += x * STICK_SPEED * seconds + (input.next ? KEY_STEP : 0.0f) - (input.previous ? KEY_STEP : 0.0f);
    goal = SDL_clamp(goal, 0.0f, 1.0f);
    at = SDL_clamp(at + (goal - at) * SDL_min(FOLLOWS * seconds, 1.0f), 0.0f, 1.0f);
}

static void draw_label(float x, float y, float room, align_t align, const char *text)
{
    const float size = 20.0f, wide = draw_text_width(FONT_BOLD, size, text) + size * 1.4f, high = 36.0f, left = align == ALIGN_RIGHT ? x - wide : x;
    if (wide + LABEL_ASIDE * 2.0f > room)
        return;
    draw_box((SDL_FRect){left, y - high, wide, high}, (SDL_FColor){0.02f, 0.03f, 0.05f, 0.78f});
    draw_text(FONT_BOLD, size, left + size * 0.7f, parts_baseline(y - high, high, size), ALIGN_LEFT, parts_white, text);
}

static void draw_views(float seconds)
{
    const SDL_FRect area = {LEFT + EDGE, VIEW_TOP, VIEW_WIDTH, VIEW_HEIGHT};
    const play_way_t other = chosen == WAY_ORIGINAL ? trial_recommended() : has_way(chosen) ? chosen : WAY_NOSTALGIA;
    move_line(area, seconds);
    if (rides) {
        stands ^= input.stand;
        rides_update(seconds, other, stands);
    }
    const play_way_t shown = rides ? rides_right() : other;
    const texture_t *left = rides ? rides_picture(WAY_ORIGINAL) : &pictures[WAY_ORIGINAL], *right = rides ? rides_picture(shown) : &pictures[shown];
    SDL_FRect part = rides ? cut_to(left, area) : without_edges(left, area);
    draw_part(left, (SDL_FRect){area.x, area.y, area.w * at, area.h}, (SDL_FRect){part.x, part.y, part.w * at, part.h}, parts_white);
    part = rides ? cut_to(right, area) : without_edges(right, area);
    draw_part(right, (SDL_FRect){area.x + area.w * at, area.y, area.w * (1.0f - at), area.h}, (SDL_FRect){part.x + part.w * at, part.y, part.w * (1.0f - at), part.h}, parts_white);
    if (rides && !stands)
        draw_box(area, (SDL_FColor){0.0f, 0.0f, 0.0f, 1.0f - rides_brightness()});
    draw_label(area.x + LABEL_ASIDE, area.y + area.h - LABEL_ASIDE, area.w * at, ALIGN_LEFT, phrase(SAY_ORIGINAL_NAME));
    draw_label(area.x + area.w - LABEL_ASIDE, area.y + area.h - LABEL_ASIDE, area.w * (1.0f - at), ALIGN_RIGHT, phrase(way_phrase(shown)));
    draw_box((SDL_FRect){area.x + area.w * at - 1.5f, area.y, 3.0f, area.h}, parts_white);
    parts_knob(area.x + area.w * at, area.y + area.h / 2.0f);
}

static float way_scale(play_way_t way)
{
    return (float)SDL_atoi(settings_resolutions[settings_picture_steps[SDL_max(trial.ways[way].step - 1, 0)].resolution]) / 100.0f;
}

static void monitor_text(char *text, size_t size)
{
    static const phrase_t what[WAYS] = {SAY_WAY_ORIGINAL, SAY_WAY_NOSTALGIA, SAY_WAY_REMASTERED};
    char times[16], monitor[160];
    float scale = way_scale(chosen);
    SDL_strlcpy(text, phrase(what[chosen]), size);
    if (chosen == WAY_ORIGINAL || !trial.ways[chosen].known)
        return;
    SDL_snprintf(monitor, sizeof monitor, phrase(scale > 1.0f ? SAY_MONITOR_MORE : scale < 1.0f ? SAY_MONITOR_LESS : SAY_MONITOR_SAME), trial.width, trial.height, times_text(times, sizeof times, scale));
    SDL_strlcat(text, " ", size);
    SDL_strlcat(text, monitor, size);
}

static void way_text(play_way_t way, char *text, size_t size)
{
    const way_result_t *result = &trial.ways[way];
    if (!result->known) {
        SDL_strlcpy(text, phrase(SAY_WAY_NEEDS_PACK), size);
        return;
    }
    const bool old = way == WAY_ORIGINAL;
    const float scale = way_scale(way);
    char times[16];
    SDL_snprintf(text, size, phrase(SAY_WAY_MANAGES), SDL_min(result->rate, result->reach), old ? OLD_ROWS * 4 / 3 : trial.width, old ? OLD_ROWS : trial.height);
    if (old || scale == 1.0f)
        return;
    SDL_strlcat(text, " (", size);
    SDL_strlcat(text, times_text(times, sizeof times, scale), size);
    SDL_strlcat(text, ")", size);
}

static bool draw_way(play_way_t way)
{
    const SDL_FRect area = {LEFT + EDGE + (CELL_WIDTH + CELL_GAP) * (float)way, CELL_TOP, CELL_WIDTH, CELL_HEIGHT};
    const int id = FIRST_ID + (int)way;
    const float size = 25.0f, small = 17.0f, warm = way == chosen ? 1.0f : ui_warmth(id) * 0.5f;
    char text[96];
    bool pressed = ui_cell(id, area, (int)way + 1);
    way_text(way, text, sizeof text);
    draw_box(area, draw_mix(draw_color("#1d2439", 1.0f), draw_color("#2c3859", 1.0f), warm));
    if (way == chosen)
        draw_box((SDL_FRect){area.x, area.y + area.h - 4.0f, area.w, 4.0f}, scene_color(preferences.game));
    draw_text(FONT_BOLD, size, area.x + 18.0f, parts_baseline(area.y + 8.0f, 32.0f, size), ALIGN_LEFT, parts_white, phrase(way_phrase(way)));
    if (way == trial_recommended())
        draw_text(FONT_TEXT, small, area.x + area.w - 18.0f, parts_baseline(area.y + 8.0f, 32.0f, size), ALIGN_RIGHT, parts_text, phrase(SAY_RECOMMENDED));
    draw_fitting(FONT_TEXT, small, area.x + 18.0f, parts_baseline(area.y + 40.0f, 24.0f, small), area.w - 36.0f, ALIGN_LEFT, parts_text, text);
    return pressed;
}

static void take_way(void)
{
    trial_use(chosen);
    if (chosen == WAY_REMASTERED && !settings.pack[0])
        menu_say(phrase(SAY_NEEDS_PACK), "");
    close_page();
}

static void draw_comparison(float seconds)
{
    static const char *const letters[] = {"key_q", "key_e"}, *const stick[] = {"right_stick", NULL}, *const aside[] = {"key_arrow_left", "key_arrow_right"}, *const cross[] = {"dpad_horizontal", NULL}, *const letter[] = {"key_p", NULL}, *const top[] = {"north", NULL};
    char foot_text[256];
    const float foot = CELL_TOP + CELL_HEIGHT + 12.0f;
    bool take = false;
    draw_ground(SAY_WAY_TITLE);
    const char *pause = phrase(stands ? SAY_HINT_GO_ON : SAY_HINT_STAND);
    const float hints = parts_hint_width(aside, cross, phrase(SAY_HINT_CHOOSE)) + parts_hint_width(letters, stick, phrase(SAY_HINT_LINE)) + (rides ? parts_hint_width(letter, top, pause) : 0.0f) - 20.0f;
    float x = parts_hint(LEFT + WIDTH - EDGE - hints, TOP + 50.0f, aside, cross, phrase(SAY_HINT_CHOOSE));
    x = parts_hint(x, TOP + 50.0f, letters, stick, phrase(SAY_HINT_LINE));
    if (rides)
        parts_hint(x, TOP + 50.0f, letter, top, pause);
    draw_views(seconds);
    ui_list(LIST_BOX, (SDL_FRect){0, 0, STAGE_WIDTH, STAGE_HEIGHT}, false);
    ui_list_end(0.0f);
    for (int i = 0; i < WAYS; i++) {
        bool was = chosen == (play_way_t)i;
        if (!draw_way((play_way_t)i))
            continue;
        take = was && input.device != DEVICE_MOUSE;
        chosen = (play_way_t)i;
    }
    const float wide = draw_text_width(FONT_BOLD, BUTTON_SIZE, phrase(SAY_WAY_TAKE)) + SLIDE + (input.device == DEVICE_MOUSE ? 0.0f : PICTURE_BEHIND(BUTTON_PICTURE) + BUTTON_PICTURE * PICTURE_SOLID * 0.5f);
    monitor_text(foot_text, sizeof foot_text);
    draw_fitting(FONT_TEXT, 18.0f, LEFT + EDGE, parts_baseline(foot + 7.0f, 34.0f, 18.0f), VIEW_WIDTH - wide - EDGE, ALIGN_LEFT, parts_text, foot_text);
    take |= draw_button(TAKE_ID, LEFT + WIDTH - EDGE - wide + SLIDE * (1.0f - ui_warmth(TAKE_ID)), foot, wide + SLIDE, SAY_WAY_TAKE, input.device == DEVICE_MOUSE ? NULL : "key_enter", "south");
    ui_end();
    int focus = ui_focused(LIST_BOX) - FIRST_ID;
    if (focus >= 0 && focus < WAYS)
        chosen = (play_way_t)focus;
    if (take)
        take_way();
    else if (input.back)
        close_page();
}

void trial_page_draw(float seconds)
{
    if (view == VIEW_MEASURES)
        draw_measuring(seconds);
    else if (view == VIEW_COMPARES)
        draw_comparison(seconds);
}
