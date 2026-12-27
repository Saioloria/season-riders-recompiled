#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "events.h"
#include "install.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "package.h"
#include "front.h"
#include "parts.h"
#include "phrases.h"
#include "pictures.h"
#include "scene.h"
#include "script.h"
#include "system.h"
#include "ui.h"
#include "window.h"

#define SMALLEST 720
#define LARGEST 1200
#define FRAME_NS (1000000000 / 60)
#define FILM_STEP (1.0f / 60.0f)
#define BAR_HEIGHT 60.0f

static SDL_Window *window;
static setup_t setup;
static char package[MAX_PATH], art[MAX_PATH];
static target_t picture_target;

static bool take_look(const char *name)
{
    static const char *const names[LOOKS] = {"windows", "macos"};
    for (int i = 0; i < LOOKS; i++) {
        if (strcmp(name, names[i]))
            continue;
        setup.look = (look_t)i;
        return true;
    }
    return false;
}

static bool take_options(int argc, char **argv)
{
    const struct {
        const char *name;
        char *value;
    } paths[] = {{"--user", options.user}, {"--log", options.log}, {"--script", options.script}, {"--shots", options.shots}, {"--package", package}};
    for (int i = 1; i < argc; i++) {
        const char *value = i + 1 < argc ? argv[i + 1] : NULL;
        bool known = false;
        for (size_t k = 0; k < SDL_arraysize(paths) && value && !known; k++)
            known = !strcmp(argv[i], paths[k].name) && GetFullPathNameA(value, MAX_PATH, paths[k].value, NULL);
        if (known) {
            i++;
        } else if (!strcmp(argv[i], "--remove")) {
            setup.removes = true;
        } else if (value && !strcmp(argv[i], "--remove-now")) {
            setup.removes = setup.removes_now = true;
            SDL_strlcpy(setup.plan.folder, argv[++i], sizeof setup.plan.folder);
        } else if (value && !strcmp(argv[i], "--update")) {
            setup.updates_now = setup.plan.waits = true;
            SDL_strlcpy(setup.plan.folder, argv[++i], sizeof setup.plan.folder);
        } else if (value && !strcmp(argv[i], "--look") && take_look(value)) {
            i++;
        } else if (value && !strcmp(argv[i], "--seconds")) {
            options.seconds = strtoul(argv[++i], NULL, 10);
        } else {
            fprintf(stderr, "unknown option or missing value: %s\n"
                            "usage: season-riders-setup [--remove] [--update FOLDER] [--look windows|macos] [--package FILE] [--log FILE]\n"
                            "       [--seconds N --user FOLDER [--script FILE] [--shots FOLDER]]\n", argv[i]);
            return false;
        }
    }
    return !options.seconds || options.user[0];
}

static int fail(const char *text)
{
    log_line("%s: %s", text, SDL_GetError());
    if (!options.seconds)
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, PRODUCT, text, NULL);
    return 1;
}

static void *read_from_package(const char *file, size_t *size)
{
    char name[256];
    SDL_snprintf(name, sizeof name, "launcher/%s", file);
    return package_find(name, size);
}

static void *read_from_folder(const char *file, size_t *size)
{
    char path[1400];
    SDL_snprintf(path, sizeof path, "%s/launcher/%s", art, file);
    return SDL_LoadFile(path, size);
}

static void find_art(void)
{
    if (setup.removes_now) {
        SDL_strlcpy(art, setup.plan.folder, sizeof art);
        pictures_from(read_from_folder);
    } else if (package_count()) {
        pictures_from(read_from_package);
    }
}

static void prepare(void)
{
    char self[MAX_PATH], here[MAX_PATH];
    GetModuleFileNameA(NULL, self, MAX_PATH);
    if (!package_open(package[0] ? package : self))
        log_line("no launcher inside");
    SDL_strlcpy(here, SDL_GetBasePath(), sizeof here);
    if (here[0])
        here[strlen(here) - 1] = 0;
    setup.removes |= !package_count() && install_is_here(here);
    if (setup.removes && !setup.removes_now)
        SDL_strlcpy(setup.plan.folder, here, sizeof setup.plan.folder);
    else if (setup.updates_now)
        setup.updates = true;
    else if (!setup.removes_now && !(setup.updates = system_installed(setup.plan.folder, sizeof setup.plan.folder) && install_is_here(setup.plan.folder)))
        system_folder(setup.plan.folder, sizeof setup.plan.folder);
    setup.plan.menu = !setup.updates || system_has_shortcut(false);
    setup.plan.desktop = setup.updates && system_has_shortcut(true);
    find_art();
}

static SDL_HitTestResult SDLCALL grab(SDL_Window *held, const SDL_Point *at, void *unused)
{
    int width;
    (void)unused;
    SDL_GetWindowSize(held, &width, NULL);
    float x = (float)at->x * STAGE_WIDTH / (float)width, y = (float)at->y * STAGE_WIDTH / (float)width;
    return y < BAR_HEIGHT && !front_over_buttons(setup.look, x) ? SDL_HITTEST_DRAGGABLE : SDL_HITTEST_NORMAL;
}

static void act(void)
{
    if (setup.wants_smaller)
        SDL_MinimizeWindow(window);
    setup.wants_smaller = false;
}

static void draw(int width, int height, SDL_FRect area, float seconds, bool calm, const char *path)
{
    gl_window = path && gl_target(&picture_target, width, height) ? picture_target.buffer : 0;
    front_update(&setup, seconds, calm);
    scene_draw_torn(width, height, area);
    draw_begin(width, height, area);
    ui_begin(seconds, calm);
    front_draw(&setup);
    ui_end();
    draw_end();
    if (path)
        window_save_picture(width, height, path);
}

static int run(void)
{
    char path[1024];
    float passed = 0.0f;
    Uint64 last = SDL_GetTicksNS();
    bool calm = window_wants_calm();
    while (!setup.quits) {
        int width, height;
        asked_t asked = {0};
        Uint64 now = SDL_GetTicksNS();
        bool film = options.seconds && script_films(passed);
        float seconds = film ? FILM_STEP : window_steady(window, SDL_min((float)(now - last) / 1e9f, 0.05f));
        passed += film ? FILM_STEP : (float)(now - last) / 1e9f;
        last = now;
        SDL_GetWindowSizeInPixels(window, &width, &height);
        SDL_FRect area = window_stage(width, height);
        if (options.seconds)
            script_update(window, passed, area);
        events_take(window, area, &asked);
        if (asked.quit)
            front_ask_to_quit(&setup);
        if (options.seconds && passed > (float)options.seconds)
            break;
        window_set_pointer(area.w / STAGE_WIDTH);
        bool wanted = options.seconds && script_wants_picture(path, sizeof path);
        draw(width, height, area, seconds, calm, wanted ? path : NULL);
        act();
        if (options.seconds && !film && SDL_GetTicksNS() - now < FRAME_NS)
            SDL_DelayNS(FRAME_NS - (SDL_GetTicksNS() - now));
        SDL_GL_SwapWindow(window);
    }
    install_stop();
    install_forget();
    log_line("the setup ends, OpenGL %s", glGetError() == GL_NO_ERROR ? "without errors" : "with errors");
    return 0;
}

int main(int argc, char **argv)
{
    if (!take_options(argc, argv))
        return 2;
    if (options.seconds) {
        int code = native32_headless();
        if (code != -1)
            return code;
        if (!GetEnvironmentVariableA("NATIVE32_HEADLESS", NULL, 0))
            return 1;
        SDL_CreateDirectory(options.user);
    }
    SDL_SetMainReady();
    if (options.log[0])
        log_open(options.log);
    phrases_guess();
    if (!SDL_Init(SDL_INIT_VIDEO))
        return fail("SDL does not start");
    prepare();
    if (options.script[0] && !script_read(options.script))
        return 1;
    if (options.shots[0])
        SDL_CreateDirectory(options.shots);
    window = window_open(PRODUCT, window_good_width(SMALLEST, LARGEST), SDL_WINDOW_BORDERLESS);
    if (!window)
        return fail("The setup needs a graphics driver with OpenGL 3.3");
    if (!scene_start() || !draw_start() || !parts_start() || !front_start())
        return fail("Files of the setup are missing. Please download it again");
    SDL_SetWindowHitTest(window, grab, NULL);
    window_set_icon(window);
    window_prepare_pointer();
    SDL_ShowWindow(window);
    return run();
}
