#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "artwork.h"
#include "controls.h"
#include "device.h"
#include "draw.h"
#include "gamepad.h"
#include "games.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "pad_state.h"
#include "menu.h"
#include "phrases.h"
#include "pictures.h"
#include "preferences.h"
#include "ribbon.h"
#include "scene.h"
#include "sharpen.h"
#include "sharpen_gpu.h"
#include "sharpening.h"
#include "textures.h"
#include "script.h"
#include "ui.h"
#include "work.h"

#define TITLE "Season Riders Recompiled"
#define STEP 16
#define STICK 0.55f
#define REPEAT_FIRST 380
#define REPEAT_NEXT 120
#define MENU_FADE 0.25f
#define SMALLEST 960
#define POINTER_SIZE 27.0f
#define FRAME_NS (1000000000 / 60)
#define FILM_STEP (1.0f / 60.0f)
#define DARK_FROM 1.52f
#define DARK_TAKES 0.42f

typedef enum { STAGE_MENU, STAGE_LEAVING, STAGE_PLAYING } stage_t;

static SDL_Window *window;
static stage_t stage;
static char root[MAX_PATH];
static int play_row;
static const char *sharpen_game;
static bool quit, asked_quit, picture_wanted, started;
static float waited;
static target_t picture_target;
static SDL_Surface *pointer_picture;
static SDL_Cursor *pointer;
static int pointer_size;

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
            known = GetFullPathNameA(argv[++i], MAX_PATH, paths[k].value, NULL) != 0;
        }
        if (!known && !strcmp(argv[i], "--version")) {
            options.version = known = true;
        } else if (!known && !strcmp(argv[i], "--textures") && i + 1 < argc) {
            sharpen_game = argv[++i];
            known = true;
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
    SDL_Rect desktop = {0, 0, 1920, 1080};
    int width = 1280;
    SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &desktop);
    for (int wanted = 1280; wanted <= 2560; wanted += 320)
        if (wanted <= desktop.w * 3 / 4 && wanted * 9 / 16 <= desktop.h * 3 / 4)
            width = wanted;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    window = SDL_CreateWindow(TITLE, width, width * 9 / 16, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!window || !SDL_GL_CreateContext(window) || !gl_load())
        return false;
    SDL_SetWindowMinimumSize(window, SMALLEST, SMALLEST * 9 / 16);
    if (!options.seconds)
        SDL_SetWindowAspectRatio(window, 16.0f / 9.0f, 16.0f / 9.0f);
    SDL_GL_SetSwapInterval(options.seconds ? 0 : 1);
    return true;
}

static void set_window(bool windowed)
{
    preferences.windowed = windowed;
    preferences_save();
    SDL_SetWindowFullscreen(window, !windowed);
}

static void set_icon(void)
{
    SDL_Surface *icon = pictures_decode("window.png");
    if (icon)
        SDL_SetWindowIcon(window, icon);
    pictures_free(icon);
}

static void set_pointer(float scale)
{
    int size = (int)(POINTER_SIZE * scale + 0.5f);
    if (input.device == DEVICE_MOUSE)
        SDL_ShowCursor();
    else
        SDL_HideCursor();
    if (!pointer_picture || size == pointer_size || size < 8)
        return;
    SDL_Surface *surface = SDL_ScaleSurface(pointer_picture, size, size * pointer_picture->h / pointer_picture->w, SDL_SCALEMODE_LINEAR);
    SDL_Cursor *made = surface ? SDL_CreateColorCursor(surface, (int)((float)size * 0.095f), (int)((float)size * 0.105f)) : NULL;
    SDL_DestroySurface(surface);
    pointer_size = size;
    if (!made) {
        log_line("the pointer stays the one of Windows: %s", SDL_GetError());
        return;
    }
    SDL_SetCursor(made);
    SDL_DestroyCursor(pointer);
    pointer = made;
}

static void prepare_pointer(void)
{
    SDL_Surface *picture = pictures_decode("pointer.png");
    pointer_picture = picture ? SDL_ConvertSurface(picture, SDL_PIXELFORMAT_ARGB8888) : NULL;
    pictures_free(picture);
    while (pointer_picture && pointer_picture->w > 128) {
        SDL_Surface *half = SDL_ScaleSurface(pointer_picture, pointer_picture->w / 2, pointer_picture->h / 2, SDL_SCALEMODE_LINEAR);
        if (!half)
            break;
        SDL_DestroySurface(pointer_picture);
        pointer_picture = half;
    }
}

static SDL_FRect stage_area(int width, int height)
{
    float w = SDL_min((float)width, (float)height * 16.0f / 9.0f);
    w = (float)((int)w / STEP * STEP);
    float h = w * 9.0f / 16.0f;
    return (SDL_FRect){(float)(int)(((float)width - w) / 2), (float)(int)(((float)height - h) / 2), w, h};
}

static bool key_counts(SDL_Scancode key)
{
    bool pressed[DEVICE_KEYS] = {0};
    pressed[key] = true;
    device_keys((uint32_t)SDL_GetTicks(), pressed);
    return !pad_state.in_use;
}

static void forget_keys(void)
{
    static const bool nothing[DEVICE_KEYS] = {0};
    device_keys((uint32_t)SDL_GetTicks(), nothing);
}

static void take_key(const SDL_KeyboardEvent *key)
{
    if (!key_counts(key->scancode))
        return;
    bool enter = key->scancode == SDL_SCANCODE_RETURN || key->scancode == SDL_SCANCODE_KP_ENTER;
    if ((enter && key->mod & SDL_KMOD_ALT) || key->scancode == SDL_SCANCODE_F11) {
        if (!key->repeat)
            set_window(!preferences.windowed);
        return;
    }
    if (!key->repeat)
        input.key = key->scancode;
    input.device = DEVICE_KEYBOARD;
    switch (key->scancode) {
    case SDL_SCANCODE_UP: case SDL_SCANCODE_W: input.y = -1; break;
    case SDL_SCANCODE_DOWN: case SDL_SCANCODE_S: input.y = 1; break;
    case SDL_SCANCODE_LEFT: case SDL_SCANCODE_A: input.x = -1; break;
    case SDL_SCANCODE_RIGHT: case SDL_SCANCODE_D: input.x = 1; break;
    case SDL_SCANCODE_TAB: input.y = key->mod & SDL_KMOD_SHIFT ? -1 : 1; break;
    case SDL_SCANCODE_Q: case SDL_SCANCODE_PAGEUP: input.previous = !key->repeat; break;
    case SDL_SCANCODE_E: case SDL_SCANCODE_PAGEDOWN: input.next = !key->repeat; break;
    case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: case SDL_SCANCODE_SPACE: input.confirm = !key->repeat; break;
    case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_BACKSPACE: input.back = !key->repeat; break;
    default: break;
    }
}

static void take_mouse(const SDL_Event *event, SDL_FRect area)
{
    float density = SDL_GetWindowPixelDensity(window);
    if (event->type == SDL_EVENT_MOUSE_MOTION) {
        input.pointer.x = (event->motion.x * density - area.x) / area.w * STAGE_WIDTH;
        input.pointer.y = (event->motion.y * density - area.y) / area.h * STAGE_HEIGHT;
        device_mouse((uint32_t)SDL_GetTicks(), (long)event->motion.x, (long)event->motion.y);
        if (!pad_state.in_use && (input.device == DEVICE_MOUSE || SDL_fabsf(event->motion.xrel) + SDL_fabsf(event->motion.yrel) > 2.0f)) {
            input.device = DEVICE_MOUSE;
            input.moved = true;
        }
    } else if (event->type == SDL_EVENT_MOUSE_WHEEL) {
        input.wheel += event->wheel.y;
        input.device = DEVICE_MOUSE;
    } else if (event->button.button == SDL_BUTTON_LEFT) {
        if (event->button.down)
            device_mouse_button((uint32_t)SDL_GetTicks());
        if (pad_state.in_use)
            return;
        input.clicked |= event->button.down;
        input.held = event->button.down;
        input.device = DEVICE_MOUSE;
    } else if (event->button.down && event->button.button == SDL_BUTTON_RIGHT) {
        input.back = true;
    } else if (event->button.down) {
        input.key = (SDL_Scancode)(MOUSE_KEY + (event->button.button == SDL_BUTTON_MIDDLE ? FIRST_MOUSE_KEY : event->button.button));
    }
}

static int direction(float stick, const char *less, const char *more)
{
    int pad = gamepad_pressed(gamepad_input(more)) - gamepad_pressed(gamepad_input(less));
    return pad ? pad : (stick > STICK) - (stick < -STICK);
}

static void take_pad(void)
{
    static const char *const names[] = {"south", "east", "left_shoulder", "right_shoulder"};
    static bool held[SDL_arraysize(names)];
    static int last_x, last_y;
    static Uint64 again;
    bool *const actions[] = {&input.confirm, &input.back, &input.previous, &input.next};
    float stick_x, stick_y;
    Uint64 now = SDL_GetTicks();
    gamepad_update();
    if (gamepad_touched()) {
        device_pad_touched((uint32_t)SDL_GetTicks());
        input.device = DEVICE_PAD;
    }
    gamepad_stick(false, &stick_x, &stick_y);
    int x = direction(stick_x, "dpad_left", "dpad_right"), y = direction(stick_y, "dpad_up", "dpad_down");
    if (y)
        x = 0;
    if (x != last_x || y != last_y || ((x || y) && now >= again)) {
        again = now + (x == last_x && y == last_y ? REPEAT_NEXT : REPEAT_FIRST);
        input.x = x ? x : input.x;
        input.y = y ? y : input.y;
    }
    last_x = x;
    last_y = y;
    for (size_t i = 0; i < SDL_arraysize(names); i++) {
        bool down = gamepad_pressed(gamepad_input(names[i]));
        *actions[i] |= down && !held[i];
        held[i] = down;
    }
}

static void take_input(SDL_FRect area)
{
    const input_t before = input;
    SDL_Event event;
    input = (input_t){.pointer = before.pointer, .held = before.held, .device = before.device};
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
            asked_quit = true;
        else if (event.type == SDL_EVENT_KEY_DOWN)
            take_key(&event.key);
        else if (event.type == SDL_EVENT_KEY_UP)
            forget_keys();
        else if (event.type == SDL_EVENT_MOUSE_MOTION || event.type == SDL_EVENT_MOUSE_WHEEL ||
                 event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_UP)
            take_mouse(&event, area);
    }
    if (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS || options.seconds)
        take_pad();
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
    SDL_ShowWindow(window);
    SDL_RaiseWindow(window);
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
        come_back(SAY_GAME_CRASHED, state == RUN_CRASHED);
    } else if (state == RUN_PLAYING && stage == STAGE_LEAVING) {
        stage = STAGE_PLAYING;
        SDL_HideWindow(window);
    }
}

static void follow_work(void)
{
    static work_state_t last;
    work_update();
    if (last == WORK_RUNNING && work.state == WORK_DONE) {
        bool first = true;
        games_forget_unloaded(work.game);
        games_refresh();
        for (int i = 0; i < GAMES; i++)
            first &= i == work.game || games[i].state == GAME_MISSING;
        if (first && phrases_speech == SPEECH_GERMAN && games_has_language(1))
            games_set_language(1);
        preferences.game = work.game;
        preferences_save();
        work_forget();
        menu_work_ended(true);
        sharpening_start(preferences.game);
    } else if (last == WORK_RUNNING && work.state == WORK_FAILED) {
        menu_work_ended(false);
    }
    last = work.state;
}

static void save_picture(int width, int height, const char *path)
{
    SDL_Surface *surface = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_ABGR8888);
    gl.BindFramebuffer(GL_FRAMEBUFFER, gl_window);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, surface->pixels);
    SDL_FlipSurface(surface, SDL_FLIP_VERTICAL);
    log_line("picture %s: %s", path, SDL_SaveBMP(surface, path) ? "ok" : SDL_GetError());
    SDL_DestroySurface(surface);
}

static void act(menu_action_t action)
{
    if (action == MENU_PLAY)
        leave(menu_row());
    else if (action == MENU_WINDOW)
        set_window(preferences.windowed);
    else if (action == MENU_QUIT)
        quit = true;
}

static void draw(int width, int height, SDL_FRect area, float seconds, bool calm)
{
    char text[128];
    menu_action_t action = MENU_NOTHING;
    bool menu = stage == STAGE_MENU;
    scene_update(seconds, menu && menu_page() == PAGE_SETTINGS, calm);
    gl_window = 0;
    if (picture_wanted && gl_target(&picture_target, width, height))
        gl_window = picture_target.buffer;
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
    waited = scene_gone() ? waited + seconds : 0.0f;
    if (waited > 1.0f) {
        SDL_snprintf(text, sizeof text, phrase(SAY_STARTING), games[preferences.game].name);
        draw_text(FONT_BOLD, 28.0f, STAGE_WIDTH / 2, 370.0f, ALIGN_CENTER, (SDL_FColor){1, 1, 1, SDL_min((waited - 1.0f) * 2.0f, 1.0f)}, text);
    }
    draw_end();
    if (menu)
        act(action);
}

static void think_about_quitting(void)
{
    if (!asked_quit)
        return;
    asked_quit = false;
    if (work.state == WORK_RUNNING && stage == STAGE_MENU)
        menu_open(PAGE_QUIT);
    else
        quit = true;
}

static bool wants_calm(void)
{
    BOOL animated = TRUE;
    SystemParametersInfoA(SPI_GETCLIENTAREAANIMATION, 0, &animated, 0);
    return !animated;
}

static float steady(float seconds)
{
    const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
    float frame = mode && mode->refresh_rate > 1.0f ? 1.0f / mode->refresh_rate : 0.0f, count = frame > 0.0f ? SDL_roundf(seconds / frame) : 0.0f;
    return count >= 1.0f && count <= 4.0f && SDL_fabsf(seconds - count * frame) < frame * 0.3f ? count * frame : seconds;
}

static int run(void)
{
    char path[1024];
    Uint64 last = SDL_GetTicksNS();
    float passed = 0.0f;
    bool calm = wants_calm();
    while (!quit) {
        int width, height;
        Uint64 now = SDL_GetTicksNS();
        float seconds = SDL_min((float)(now - last) / 1e9f, 0.05f);
        bool film = options.seconds && script_films(passed);
        seconds = film ? FILM_STEP : steady(seconds);
        passed += film ? FILM_STEP : (float)(now - last) / 1e9f;
        last = now;
        SDL_GetWindowSizeInPixels(window, &width, &height);
        SDL_FRect area = stage_area(width, height);
        if (options.seconds)
            script_update(window, passed, area);
        take_input(area);
        follow_work();
        sharpening_update();
        follow_game();
        think_about_quitting();
        artwork_update();
        if (options.seconds && passed > (float)options.seconds)
            break;
        if (stage == STAGE_PLAYING || SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED || area.w < STEP) {
            SDL_Delay(60);
            continue;
        }
        set_pointer(area.w / STAGE_WIDTH);
        if (stage == STAGE_LEAVING && (input.confirm || input.clicked) && scene_leaving() > MENU_FADE)
            scene_hurry();
        picture_wanted = options.seconds && script_wants_picture(path, sizeof path);
        draw(width, height, area, seconds, calm);
        if (options.seconds) {
            glFinish();
            script_frame(SDL_GetTicksNS() - now);
            if (picture_wanted)
                save_picture(width, height, path);
            Uint64 used = SDL_GetTicksNS() - now;
            if (used < FRAME_NS && !film)
                SDL_DelayNS(FRAME_NS - used);
        }
        SDL_GL_SwapWindow(window);
    }
    log_line("the launcher ends, OpenGL %s", glGetError() == GL_NO_ERROR ? "without errors" : "with errors");
    return 0;
}

static void tell_progress(int done, int whole)
{
    printf("part %.4f\n", (double)done / SDL_max(whole, 1));
    fflush(stdout);
}

static int sharpen_textures(void)
{
    size_t size;
    int number = games_by_id(sharpen_game);
    void *network = pictures_read(ARTWORK_NETWORK, &size);
    SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_LOW);
    bool ok = number >= 0 && games[number].state != GAME_MISSING && network && sharpen_start(network, size) && open_window() && sharpen_gpu_start() &&
              textures_make(games[number].folder, tell_progress);
    SDL_free(network);
    printf(ok ? "done\n" : "failed\n");
    return !ok;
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
        int code = native32_headless();
        if (code != -1)
            return code;
        if (!GetEnvironmentVariableA("NATIVE32_HEADLESS", NULL, 0)) {
            log_line("no hidden desktop for the test run, not starting it on the visible one");
            return 1;
        }
    }
    SDL_SetMainReady();
    SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");
    if (!SDL_Init(SDL_INIT_VIDEO))
        return fail("SDL does not start");
    games_find_root(root);
    if (!options.log[0])
        SDL_snprintf(options.log, sizeof options.log, "%s\\launcher.log", games_settings_folder());
    log_open(options.log);
    log_line(TITLE " " SR_VERSION ", launcher");
    log_line("project folder %s", games_root()[0] ? games_root() : "not found");
    preferences_load();
    controls_load();
    games_refresh();
    if (sharpen_game)
        return sharpen_textures();
    gamepad_start();
    if (options.script[0] && !script_read(options.script))
        return 1;
    if (options.shots[0])
        SDL_CreateDirectory(options.shots);
    if (!open_window())
        return fail("The launcher needs a graphics driver with OpenGL 3.3");
    if (!scene_start() || !ribbon_start() || !draw_start() || !menu_start() || !artwork_start())
        return fail("Files of the launcher are missing. They are in the folder launcher next to the program");
    set_icon();
    prepare_pointer();
    SDL_SetWindowFullscreen(window, !preferences.windowed);
    SDL_ShowWindow(window);
    int code = run();
    artwork_stop();
    sharpening_stop();
    work_stop();
    SDL_Quit();
    return code;
}
