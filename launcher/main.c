#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "api.h"
#include "artwork.h"
#include "book.h"
#include "controls.h"
#include "draw.h"
#include "events.h"
#include "gamepad.h"
#include "game_files.h"
#include "games.h"
#include "hidden.h"
#include "log.h"
#include "old_saves.h"
#include "options.h"
#include "menu.h"
#include "parts.h"
#include "phrases.h"
#include "platform.h"
#include "pictures.h"
#include "preferences.h"
#include "rides.h"
#include "ribbon.h"
#include "scene.h"
#include "settings.h"
#include "sharpen.h"
#include "pack_add.h"
#include "pack_maker.h"
#include "reshade_setup.h"
#include "textures.h"
#include "trial.h"
#include "trial_page.h"
#include "script.h"
#include "ui.h"
#include "updates.h"
#include "window.h"
#include "work.h"

#define TITLE "Season Riders Recompiled"
#define LEAST_STAGE 16
#define MENU_FADE 0.25f
#define SMALLEST 960
#define FRAME_NS (1000000000 / 60)
#define FILM_STEP (1.0f / 60.0f)
#define DARK_FROM 1.52f
#define DARK_TAKES 0.42f
#define STILL_NS (1000000000 / 24)

typedef enum { STAGE_MENU, STAGE_LEAVING, STAGE_PLAYING } stage_t;

static SDL_Window *window;
static stage_t stage;
static char root[OPTION_PATH];
static int play_row;
static bool quit, picture_wanted, started;
static float waited;
static target_t picture_target, still_target;
static bool still;

static bool take_options(int argc, char **argv)
{
    const struct {
        const char *name;
        char *value;
    } paths[] = {{"--root", root}, {"--user", options.user}, {"--log", options.log}, {"--script", options.script}, {"--shots", options.shots}};
    for (int i = 1; i < argc; i++) {
        bool known = false;
        for (size_t k = 0; k < SDL_arraysize(paths) && i + 1 < argc && !known; k++) {
            if (strcmp(argv[i], paths[k].name))
                continue;
            known = platform_full_path(argv[++i], paths[k].value, OPTION_PATH);
        }
        if (!known && !strcmp(argv[i], "--version")) {
            options.version = known = true;
        } else if (!known && !strcmp(argv[i], "--seconds") && i + 1 < argc) {
            options.seconds = strtoul(argv[++i], NULL, 10);
            known = options.seconds != 0;
        }
        if (!known) {
            fprintf(stderr, "unknown option or missing value: %s\n"
                            "usage: season-riders-launcher [--root PROJECT] [--user FOLDER] [--log FILE] [--version]\n"
                            "       [--seconds N [--script FILE] [--shots FOLDER]]\n", argv[i]);
            return false;
        }
    }
    return true;
}

static int fail(const char *text)
{
    log_line("%s: %s", text, SDL_GetError());
    if (!options.seconds)
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, TITLE, text, NULL);
    return 1;
}

static bool open_window(void)
{
    window = window_open(TITLE, window_good_width(1280, 2560), SDL_WINDOW_RESIZABLE);
    if (!window)
        return false;
    int width;
    SDL_GetWindowSize(window, &width, NULL);
    SDL_SetWindowMinimumSize(window, SDL_min(width, SMALLEST), SDL_min(width, SMALLEST) * 9 / 16);
    return true;
}

static void set_window(int display)
{
    preferences.display = display;
    preferences_save();
    window_show_as(window, display);
}

static void leave(int row)
{
    play_row = row;
    stage = STAGE_LEAVING;
    started = false;
    waited = 0.0f;
    scene_leave();
}

static void come_back(phrase_t text, bool tell)
{
    stage = STAGE_MENU;
    controls_load();
    games_refresh();
    scene_come_back();
    if (tell)
        menu_say(phrase(text), games[preferences.game].name);
    if (!hidden_window()) {
        SDL_ShowWindow(window);
        SDL_RaiseWindow(window);
    }
}

static void follow_game(void)
{
    if (stage == STAGE_MENU || (stage == STAGE_LEAVING && !scene_gone()))
        return;
    if (!started) {
        started = games_play(preferences.game, play_row);
        if (!started)
            come_back(SAY_GAME_FAILED, true);
        return;
    }
    run_state_t state = games_running();
    if (state == RUN_ENDED || state == RUN_CRASHED) {
        come_back(SAY_GAME_FAILED, false);
        if (state == RUN_CRASHED)
            menu_open(PAGE_CRASH);
    } else if (state == RUN_PLAYING && stage == STAGE_LEAVING) {
        stage = STAGE_PLAYING;
        SDL_HideWindow(window);
    }
}

static int SDLCALL write_names(void *unused)
{
    (void)unused;
    for (int i = 0; i < GAMES; i++)
        if (games[i].state != GAME_MISSING && !textures_have_names(games[i].folder))
            textures_write_names(games[i].folder);
    return 0;
}

static void name_textures(void)
{
    SDL_DetachThread(SDL_CreateThread(write_names, "names", NULL));
}

static void build_again(void)
{
    static bool tried[GAMES];
    int game = work.state == WORK_IDLE && stage == STAGE_MENU ? games_find_outdated() : -1;
    if (game < 0 || tried[game])
        return;
    tried[game] = true;
    work_again(game);
}

static void show_found_game(bool began)
{
    static int shown;
    if (!began && work.game != shown && preferences.game == shown && menu_page() != PAGE_SETTINGS)
        menu_choose(work.game);
    shown = work.game;
}

static void follow_work(void)
{
    static work_state_t last;
    work_update();
    if (work.state == WORK_RUNNING && !work.again)
        show_found_game(last != WORK_RUNNING);
    if (last == WORK_RUNNING && work.state == WORK_DONE && work.again) {
        games_refresh();
        work_forget();
    } else if (last == WORK_RUNNING && work.state == WORK_DONE) {
        bool first = true;
        games_forget_unloaded(work.game);
        games_refresh();
        old_saves_look();
        for (int i = 0; i < GAMES; i++)
            first &= i == work.game || games[i].state == GAME_MISSING;
        if (first && phrases_speech == SPEECH_GERMAN && games_has_language(1))
            games_set_language(1);
        preferences.game = work.game;
        preferences_save();
        work_forget();
        menu_work_ended(true);
        name_textures();
    } else if (last == WORK_RUNNING && work.state == WORK_FAILED) {
        menu_work_ended(false);
    }
    last = work.state;
    build_again();
}

static void act(menu_action_t action)
{
    if (action == MENU_PLAY)
        leave(menu_row());
    else if (action == MENU_WINDOW)
        set_window(preferences.display);
    else if (action == MENU_UPDATE && work.state != WORK_RUNNING)
        quit = updates_install();
    else if (action == MENU_QUIT)
        quit = true;
}

static void draw_still(int width, int height, SDL_FRect area, float seconds, bool calm)
{
    const float scale = area.w / STAGE_WIDTH;
    gl_window = 0;
    if (picture_wanted && gl_target(&picture_target, width, height))
        gl_window = picture_target.buffer;
    draw_begin(width, height, area);
    ui_begin(seconds, calm);
    draw_part(&still_target.color, (SDL_FRect){-area.x / scale, -area.y / scale, (float)width / scale, (float)height / scale}, (SDL_FRect){0, 1, 1, -1}, (SDL_FColor){1, 1, 1, 1});
    trial_page_draw(seconds);
    draw_end();
}

static void draw_drop(void)
{
    char text[128];
    bool missing = games[preferences.game].state == GAME_MISSING;
    SDL_snprintf(text, sizeof text, phrase(missing ? SAY_DROP_NOWHERE : SAY_DROP), phrase(SAY_AUTUMN + preferences.game));
    draw_box((SDL_FRect){-STAGE_WIDTH, -STAGE_HEIGHT, STAGE_WIDTH * 3.0f, STAGE_HEIGHT * 3.0f}, (SDL_FColor){0.02f, 0.03f, 0.07f, 0.94f});
    parts_icon(missing ? ICON_DISC : ICON_MODS, STAGE_WIDTH / 2.0f - 36.0f, 270.0f, 72.0f, 1.0f);
    draw_text(FONT_BOLD, 32.0f, STAGE_WIDTH / 2.0f, 410.0f, ALIGN_CENTER, parts_white, text);
}

static void draw(int width, int height, SDL_FRect area, float seconds, bool calm)
{
    char text[128];
    menu_action_t action = MENU_NOTHING;
    bool menu = stage == STAGE_MENU;
    scene_update(seconds, menu && menu_page() == PAGE_SETTINGS, calm);
    const bool boxed = menu && trial_page_is_open(), keeps = boxed && trial_page_measures();
    const input_t full = input;
    if (still && keeps && still_target.color.width == width && still_target.color.height == height) {
        draw_still(width, height, area, seconds, calm);
        return;
    }
    still = keeps && gl_target(&still_target, width, height);
    gl_window = still ? still_target.buffer : 0;
    if (!still && picture_wanted && gl_target(&picture_target, width, height))
        gl_window = picture_target.buffer;
    if (boxed)
        input = (input_t){.pointer = {-1.0f, -1.0f}, .device = input.device};
    scene_draw(width, height, area);
    draw_begin(width, height, area);
    ui_begin(seconds, calm);
    scene_draw_front();
    float opacity = SDL_clamp(1.0f - scene_leaving() / MENU_FADE, 0.0f, 1.0f), dark = SDL_clamp((scene_leaving() - DARK_FROM) / DARK_TAKES, 0.0f, 1.0f);
    if (!menu)
        input = (input_t){.pointer = input.pointer, .device = input.device};
    if (opacity > 0.0f)
        action = menu_draw(seconds, opacity);
    draw_move(0.0f);
    draw_fade(1.0f);
    draw_box((SDL_FRect){0, 0, STAGE_WIDTH, STAGE_HEIGHT}, (SDL_FColor){0, 0, 0, dark * dark * (3.0f - 2.0f * dark)});
    if (menu && !boxed && events_drop_hovers())
        draw_drop();
    waited = scene_gone() ? waited + seconds : 0.0f;
    if (waited > 1.0f) {
        SDL_snprintf(text, sizeof text, phrase(SAY_STARTING), games[preferences.game].name);
        draw_text(FONT_BOLD, 28.0f, STAGE_WIDTH / 2, 370.0f, ALIGN_CENTER, (SDL_FColor){1, 1, 1, SDL_min((waited - 1.0f) * 2.0f, 1.0f)}, text);
    }
    if (boxed)
        input = full;
    if (boxed && !still)
        trial_page_draw(seconds);
    draw_end();
    if (still)
        draw_still(width, height, area, seconds, calm);
    else if (menu)
        act(action);
}

static void answer(asked_t asked)
{
    static int large = DISPLAY_BORDERLESS;
    if (preferences.display != DISPLAY_WINDOW)
        large = preferences.display;
    if (asked.window)
        set_window(preferences.display == DISPLAY_WINDOW ? large : DISPLAY_WINDOW);
    if (asked.dropped && stage == STAGE_MENU && !trial_page_is_open()) {
        const char *files[DROPPED_FILES];
        book_add_dropped(files, events_dropped(files));
    }
    if (!asked.quit)
        return;
    if (work.state == WORK_RUNNING && stage == STAGE_MENU)
        menu_open(PAGE_QUIT);
    else
        quit = true;
}

static int run(void)
{
    char path[1024];
    Uint64 last = SDL_GetTicksNS();
    float passed = 0.0f;
    bool calm = window_wants_calm();
    while (!quit) {
        int width, height;
        Uint64 now = SDL_GetTicksNS();
        float seconds = SDL_min((float)(now - last) / 1e9f, 0.05f);
        bool film = options.seconds && script_films(passed);
        seconds = film ? FILM_STEP : window_steady(window, seconds);
        passed += film ? FILM_STEP : (float)(now - last) / 1e9f;
        last = now;
        SDL_GetWindowSizeInPixels(window, &width, &height);
        SDL_FRect area = window_stage(width, height);
        if (options.seconds)
            script_update(window, passed, area);
        asked_t asked = {0};
        events_take(window, area, &asked);
        follow_work();
        follow_game();
        if (stage == STAGE_MENU)
            trial_page_update(window, calm);
        answer(asked);
        artwork_update();
        if (options.seconds && passed > (float)options.seconds)
            break;
        if (stage == STAGE_PLAYING || SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED || area.w < LEAST_STAGE) {
            SDL_Delay(60);
            continue;
        }
        window_set_pointer(window, area.w / STAGE_WIDTH);
        if (stage == STAGE_LEAVING && (input.confirm || input.clicked) && scene_leaving() > MENU_FADE)
            scene_hurry();
        picture_wanted = options.seconds && script_wants_picture(path, sizeof path);
        draw(width, height, area, seconds, calm);
        if (options.seconds) {
            glFinish();
            script_frame(SDL_GetTicksNS() - now);
            if (picture_wanted)
                window_save_picture(width, height, path);
            Uint64 used = SDL_GetTicksNS() - now;
            if (used < FRAME_NS && !film)
                SDL_DelayNS(FRAME_NS - used);
        }
        SDL_GL_SwapWindow(window);
        if (trial_page_measures() && SDL_GetTicksNS() - now < STILL_NS)
            SDL_DelayNS(STILL_NS - (SDL_GetTicksNS() - now));
    }
    log_line("the launcher ends, OpenGL %s", glGetError() == GL_NO_ERROR ? "without errors" : "with errors");
    return 0;
}

static int run_plain(void)
{
    const game_t *game = &games[preferences.game];
    log_line("no OpenGL, only a plain window");
    for (;;) {
        const SDL_MessageBoxButtonData buttons[] = {{SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, phrase(SAY_QUIT)}, {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, phrase(SAY_RIDE)}};
        bool playable = game->state == GAME_PLAYABLE;
        const SDL_MessageBoxData box = {SDL_MESSAGEBOX_INFORMATION, NULL, TITLE, phrase(playable ? SAY_PLAIN : SAY_PLAIN_NO_GAME), playable ? 2 : 1, buttons, NULL};
        int pressed = 0;
        if (options.seconds || !SDL_ShowMessageBox(&box, &pressed) || !pressed || !games_play(preferences.game, game->save_count ? 0 : -1))
            return 0;
        while (games_running() == RUN_STARTING || games_running() == RUN_PLAYING)
            SDL_Delay(200);
        games_refresh();
    }
}

int main(int argc, char **argv)
{
    if (!take_options(argc, argv))
        return 2;
    if (options.version) {
        printf(TITLE " " SR_VERSION ", launcher\n");
        return 0;
    }
    if (options.seconds) {
        int code = platform_headless();
        if (code != -1)
            return code;
    }
    SDL_SetMainReady();
    SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");
    if (!SDL_Init(SDL_INIT_VIDEO))
        return fail("SDL does not start");
    games_find_root(root);
    if (!options.log[0])
        SDL_snprintf(options.log, sizeof options.log, "%s/launcher.log", games_settings_folder());
    log_open(options.log);
    log_line(TITLE " " SR_VERSION ", launcher");
    log_line("project folder %s", games_root()[0] ? games_root() : "not found");
    preferences_load();
    controls_load();
    games_refresh();
    old_saves_look();
    name_textures();
    gamepad_start();
    if (options.script[0] && !script_read(options.script))
        return 1;
    if (options.shots[0])
        SDL_CreateDirectory(options.shots);
    if (!open_window())
        return run_plain();
    if (!scene_start() || !ribbon_start() || !draw_start() || !menu_start() || !artwork_start())
        return fail("Files of the launcher are missing. They are in the folder launcher next to the program");
    updates_look();
    window_set_icon(window);
    window_prepare_pointer();
    window_show_as(window, preferences.display);
    if (!hidden_window())
        SDL_ShowWindow(window);
    int code = run();
    updates_close();
    artwork_stop();
    maker_close();
    pack_add_stop();
    game_files_stop();
    reshade_setup_close();
    textures_stop_saving();
    trial_stop();
    rides_close();
    work_stop();
    SDL_Quit();
    return code;
}
