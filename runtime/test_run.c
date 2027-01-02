#include "test_run.h"
#include "trace9.h"

#include <SDL3/SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "system.h"

#include "crash_report.h"
#include "direct3d.h"
#include "display.h"
#include "draw_list.h"
#include "engine.h"
#include "film.h"
#include "focus.h"
#include "guest.h"
#include "hooks.h"
#include "hud.h"
#include "input.h"
#include "log.h"
#include "mouse.h"
#include "options.h"
#include "pace.h"
#include "settings.h"
#include "trial.h"
#include "quality.h"
#include "render9.h"
#include "render9_ways.h"
#include "pointer.h"
#include "profile.h"
#include "prompts.h"
#include "sound.h"
#include "window.h"

#define MAX_STEPS 1024
#define PAUSE 15

typedef struct {
    double seconds;
    char command[16];
    char text[256];
    int values[2];
} step_t;

static step_t steps[MAX_STEPS];
static int step_count;
static uint64_t started;
static void *game_thread;
static bool heard_end;

static bool is_command(const char *name)
{
    static const char *const names[] = {"move", "drag", "click", "down", "up", "key", "press", "release", "type", "shot", "profile", "pad", "finger", "window_key", "object",
                                        "mount", "focus", "tree", "tremble", "controller", "size", "title", "shape", "fullscreen", "choose", "script", "mouse_button", "wheel", "swipe", "crash", "slow", "stutter", "battery", "quality", "resolution", "draws", "looks", "compare", "film", "measure", "kinds", "trial", "ways", "quests", "listen", "close"};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++)
        if (!strcmp(name, names[i]))
            return true;
    return false;
}

static bool read_script(const char *path)
{
    FILE *file;
    char line[320];
    int number = 0;
    if (fopen_s(&file, path, "r")) {
        log_line("cannot read the script %s", path);
        return false;
    }
    while (fgets(line, sizeof line, file)) {
        step_t step = {0};
        number++;
        int count = sscanf(line, "%lf %15s %255[^\r\n]", &step.seconds, step.command, step.text);
        if (count <= 0)
            continue;
        if (count < 2 || step_count == MAX_STEPS || !is_command(step.command) ||
            (step_count && step.seconds < steps[step_count - 1].seconds)) {
            log_line("%s, line %d is wrong: %s", path, number, line);
            fclose(file);
            return false;
        }
        sscanf(step.text, "%i %i", &step.values[0], &step.values[1]);
        steps[step_count++] = step;
    }
    fclose(file);
    return true;
}

static void wait_until(double seconds)
{
    if (film_counts()) {
        film_wait(started + (uint64_t)(seconds * 1e9));
        return;
    }
    for (double left; (left = seconds - (double)(film_nanoseconds() - started) / 1e9) > 0;)
        Sleep(film_runs() ? 1 : (DWORD)(left * 1000) + 1);
}

static void rest(int milliseconds)
{
    if (film_counts())
        film_wait(film_nanoseconds() + (uint64_t)milliseconds * SDL_NS_PER_MS);
    else
        Sleep((DWORD)milliseconds);
}

static void wait_frames(unsigned count)
{
    if (film_counts()) {
        film_wait_pictures((int)count);
        return;
    }
    unsigned target = direct3d_frames() + count;
    for (int i = 0; i < 400 && direct3d_frames() < target; i++)
        Sleep(5);
}

static void take_picture(const char *name, bool compared)
{
    char path[MAX_PATH], before[MAX_PATH];
    if (!options.shots[0])
        return;
    prompts_report();
    snprintf(path, sizeof path, "%s" FOLDER_MARK "%s.bmp", options.shots, name);
    snprintf(before, sizeof before, "%s" FOLDER_MARK "%s-before.bmp", options.shots, name);
    if (!direct3d_request_picture(path, compared ? before : NULL))
        recomp_report_state("no frames");
}

static void move_cursor(int x, int y)
{
    pointer_test_place(x, y);
    wait_frames(3);
}

static void change_focus(bool focused)
{
    pointer_test_focus(focused);
    PostMessageA(display_window(), focused ? WM_SETFOCUS : WM_KILLFOCUS, 0, 0);
}

static void button(bool down, bool right)
{
    static WPARAM held;
    UINT message = right ? (down ? WM_RBUTTONDOWN : WM_RBUTTONUP) : (down ? WM_LBUTTONDOWN : WM_LBUTTONUP);
    WPARAM key = right ? MK_RBUTTON : MK_LBUTTON;
    held = down ? held | key : held & ~key;
    if (right)
        pointer_test_right(down);
    window_test_mouse(message, held);
    wait_frames(3);
}

static UINT scan_of(int key)
{
#ifdef _WIN32
    return MapVirtualKeyA((UINT)key, MAPVK_VK_TO_VSC);
#else
    (void)key;
    return 0;
#endif
}

static void need_effects(void)
{
    if (!settings.try_effects)
        log_line("test run: the effects are off, --setting try_effects=on brings them");
}

static void choose_looks(const char *text)
{
    quality_follow_settings();
    settings.own_effects = true;
    static const struct {
        const char *name;
        style_t style;
        strength_t strength;
    } known[] = {{"original", STYLE_ORIGINAL, STRENGTHS}, {"original_plus", STYLE_ORIGINAL_PLUS, STRENGTHS}, {"remastered", STYLE_REMASTERED, STRENGTHS},
                 {"modern_light", STYLE_REMASTERED_PLUS, STRENGTH_LIGHT}, {"modern_medium", STYLE_REMASTERED_PLUS, STRENGTH_MEDIUM}, {"modern", STYLE_REMASTERED_PLUS, STRENGTH_HIGH}};
    char name[32], pack[sizeof settings.pack];
    int amount, used;
    SDL_strlcpy(pack, settings.pack, sizeof pack);
    while (sscanf(text, "%31s%n", name, &used) == 1) {
        text += used;
        for (size_t i = 0; i < sizeof known / sizeof known[0]; i++)
            if (!strcmp(name, known[i].name)) {
                settings_use_style(known[i].style, "");
                if (known[i].style != STYLE_REMASTERED)
                    SDL_strlcpy(settings.pack, pack, sizeof settings.pack);
                quality_test_looks(NULL);
                settings.filter = settings.rain = 0;
                if (known[i].strength != STRENGTHS) {
                    need_effects();
                    settings_use_strength(known[i].strength);
                }
                display_picture_changed();
            }
        const struct {
            const char *name;
            int *number, count;
        } others[] = {{"filter", &settings.filter, FILTERS}, {"filter_strength", &settings.filter_strength, FILTER_STRENGTHS}, {"rain", &settings.rain, RAINS}};
        for (int i = 0; i < 3; i++)
            if (!strcmp(name, others[i].name) && sscanf(text, "%d%n", &amount, &used) == 1) {
                need_effects();
                *others[i].number = SDL_clamp(amount, 0, others[i].count - 1);
                text += used;
            }
        for (int i = 0; i < SCENE_LOOKS; i++)
            if (!strcmp(name, settings_scene_names[i]) && sscanf(text, "%d%n", &amount, &used) == 1) {
                int levels[SCENE_LOOKS];
                need_effects();
                memcpy(levels, quality_looks(), sizeof levels);
                levels[i] = SDL_clamp(amount, 0, settings_look_levels((scene_look_t)i) - 1);
                quality_test_looks(levels);
                text += used;
            }
    }
}

#define ROUNDS 13

static float measure_looks(const int *levels)
{
    quality_test_looks(levels);
    wait_frames(12);
    render9_measure(true);
    wait_frames(20);
    render9_measure(false);
    wait_frames(2);
    return render9_measured();
}

static int SDLCALL by_value(const void *left, const void *right)
{
    float a = *(const float *)left, b = *(const float *)right;
    return (a > b) - (a < b);
}

static void measure(const char *name)
{
    char path[MAX_PATH];
    float times[SCENE_LOOKS + 2][ROUNDS], more[SCENE_LOOKS + 2][ROUNDS];
    FILE *file;
    snprintf(path, sizeof path, "%s" FOLDER_MARK "%s.csv", options.shots, name);
    if (fopen_s(&file, path, "w")) {
        log_line("cannot write %s", path);
        return;
    }
    uint32_t rate = options.frame_rate;
    options.frame_rate = 1000;
    for (int round = -1; round < ROUNDS; round++)
        for (int i = 0; i < SCENE_LOOKS + 2; i++) {
            int levels[SCENE_LOOKS];
            for (int k = 0; k < SCENE_LOOKS; k++)
                levels[k] = settings_look_is_built((scene_look_t)k) && (i == k + 1 || i == SCENE_LOOKS + 1) ? settings_look_levels((scene_look_t)k) - 1 : 0;
            float took = measure_looks(levels);
            if (round < 0)
                continue;
            times[i][round] = took;
            more[i][round] = took - times[0][round];
        }
    options.frame_rate = rate;
    quality_test_looks(NULL);
    fprintf(file, "look,ms,more,least,most\n");
    for (int i = 0; i < SCENE_LOOKS + 2; i++) {
        SDL_qsort(times[i], ROUNDS, sizeof times[i][0], by_value);
        SDL_qsort(more[i], ROUNDS, sizeof more[i][0], by_value);
        fprintf(file, "%s,%.2f,%.2f,%.2f,%.2f\n", !i ? "off" : i > SCENE_LOOKS ? "all" : settings_scene_names[i - 1], times[i][ROUNDS / 2], more[i][ROUNDS / 2], more[i][ROUNDS / 4], more[i][ROUNDS - 1 - ROUNDS / 4]);
    }
    fclose(file);
    log_line("measured: %.2f ms without looks, %.2f ms with all", times[0][ROUNDS / 2], times[SCENE_LOOKS + 1][ROUNDS / 2]);
}

static void run_step(const step_t *step)
{
    const char *command = step->command;
    int value = step->values[0];
    if (!strcmp(command, "move")) {
        move_cursor(value, step->values[1]);
    } else if (!strcmp(command, "drag")) {
        pointer_test_move(value, step->values[1]);
    } else if (!strcmp(command, "click")) {
        button(true, value != 0);
        button(false, value != 0);
    } else if (!strcmp(command, "down") || !strcmp(command, "up")) {
        button(command[0] == 'd', value != 0);
    } else if (!strcmp(command, "wheel")) {
        window_test_mouse(WM_MOUSEWHEEL, MAKEWPARAM(0, (WORD)(SHORT)(value * WHEEL_DELTA)));
        wait_frames(3);
    } else if (!strcmp(command, "swipe")) {
        mouse_test_swipe(value, step->values[1]);
    } else if ((!strcmp(command, "press") || !strcmp(command, "release") || !strcmp(command, "key")) && !value) {
        log_line("unknown key: %s, a DirectInput code such as 0x1C is needed", step->text);
    } else if (!strcmp(command, "press") || !strcmp(command, "release")) {
        input_test_key(value, command[0] == 'p');
    } else if (!strcmp(command, "key")) {
        input_test_key(value, true);
        rest(step->values[1] ? step->values[1] : 100);
        input_test_key(value, false);
    } else if (!strcmp(command, "type")) {
        for (const char *c = step->text; *c; c++) {
            PostMessageA(display_window(), WM_CHAR, (WPARAM)(unsigned char)*c, 0);
            wait_frames(3);
        }
    } else if (!strcmp(command, "object")) {
        engine_queue(REQUEST_CLICK, step->text);
    } else if (!strcmp(command, "choose")) {
        focus_choose(step->text);
    } else if (!strcmp(command, "mouse_button")) {
        input_test_mouse_button(value, step->values[1] != 0);
    } else if (!strcmp(command, "script")) {
        engine_queue(REQUEST_SCRIPT, step->text);
    } else if (!strcmp(command, "tree")) {
        engine_queue(REQUEST_TREE, step->text);
    } else if (!strcmp(command, "quests")) {
        engine_queue(REQUEST_QUESTS, "");
    } else if (!strcmp(command, "crash")) {
        *(volatile int *)guest_pointer(0x10) = value;
    } else if (!strcmp(command, "stutter")) {
        hud_test_stutter(value);
    } else if (!strcmp(command, "battery")) {
        pace_test_battery(value != 0);
    } else if (!strcmp(command, "slow")) {
        quality_test_slow(value);
    } else if (!strcmp(command, "quality") || !strcmp(command, "resolution")) {
        *(command[0] == 'q' ? &settings.quality : &settings.resolution) = value;
        display_picture_changed();
    } else if (!strcmp(command, "looks")) {
        choose_looks(step->text);
        wait_frames(3);
    } else if (!strcmp(command, "kinds")) {
        render9_show_kinds(value);
    } else if (!strcmp(command, "trial")) {
        need_effects();
        trial_ask();
    } else if (!strcmp(command, "measure")) {
        measure(step->text);
    } else if (!strcmp(command, "film")) {
        film_start((float)atof(step->text));
    } else if (!strcmp(command, "draws")) {
        char path[MAX_PATH];
        snprintf(path, sizeof path, "%s" FOLDER_MARK "%s.csv", options.shots, step->text);
        draw_list_ask(path);
        wait_frames(3);
    } else if (!strcmp(command, "ways")) {
        char path[MAX_PATH];
        snprintf(path, sizeof path, "%s" FOLDER_MARK "%s.csv", options.shots, step->text);
        ways_write(path);
    } else if (!strcmp(command, "mount")) {
        engine_queue(REQUEST_MOUNT, "");
    } else if (!strcmp(command, "focus")) {
        window_test_behind(value == 2);
        change_focus(value == 1);
    } else if (!strcmp(command, "close")) {
        SDL_PushEvent(&(SDL_Event){.type = SDL_EVENT_QUIT});
    } else if (!strcmp(command, "size")) {
        display_ask_size(value, step->values[1]);
    } else if (!strcmp(command, "title")) {
        window_test_title();
    } else if (!strcmp(command, "shape")) {
        settings.old_shape = value != 0;
        display_ask(settings.fullscreen);
    } else if (!strcmp(command, "fullscreen")) {
        settings.fullscreen = value != 0;
        display_ask(value != 0);
    } else if (!strcmp(command, "tremble")) {
        pointer_test_tremble(value != 0);
    } else if (!strcmp(command, "controller")) {
        if (!input_test_controller(step->text))
            log_line("unknown controller: %s", step->text);
    } else if (!strcmp(command, "pad")) {
        char name[32] = "";
        float amount = 0.0f;
        sscanf(step->text, "%31s %f", name, &amount);
        if (!input_test_pad(name, amount))
            log_line("unknown button or axis: %s", name);
    } else if (!strcmp(command, "finger")) {
        float x = 0.5f, y = 0.5f;
        bool down = sscanf(step->text, "%*s %f %f", &x, &y) == 2;
        if (!input_test_finger(step->text[0] == 'r', down, x, y))
            log_line("no touchpad: %s", SDL_GetError());
    } else if (!strcmp(command, "window_key")) {
        LPARAM scan = (LPARAM)scan_of(value) << 16 | 1;
        PostMessageA(display_window(), WM_KEYDOWN, (WPARAM)value, scan);
        rest(step->values[1] ? step->values[1] : 100);
        PostMessageA(display_window(), WM_KEYUP, (WPARAM)value, scan | 0xC0000000);
    } else if (!strcmp(command, "profile")) {
        profile_report();
        if (strcmp(step->text, "stop"))
            profile_start(game_thread);
    } else {
        take_picture(step->text, !strcmp(command, "compare"));
    }
}

static bool over(void)
{
    return (double)(film_nanoseconds() - started) / 1e9 >= options.seconds;
}

static void listen(void)
{
    char path[MAX_PATH + 8], line[320];
    long at = 0;
    FILE *file;
    snprintf(path, sizeof path, "%s.more", options.script);
    log_line("listening to %s", path);
    while (!over()) {
        step_t step = {0};
        rest(PAUSE);
        if (fopen_s(&file, path, "rb"))
            continue;
        fseek(file, at, SEEK_SET);
        bool whole = fgets(line, sizeof line, file) && strchr(line, '\n');
        if (whole)
            at = ftell(file);
        fclose(file);
        if (!whole || sscanf(line, "%15s %255[^\r\n]", step.command, step.text) < 1)
            continue;
        if (!strcmp(step.command, "end")) {
            heard_end = true;
            return;
        }
        if (!is_command(step.command)) {
            log_line("unknown command: %s", line);
            continue;
        }
        sscanf(step.text, "%i %i", &step.values[0], &step.values[1]);
        log_line("step: %s %s", step.command, step.text);
        run_step(&step);
        wait_frames(2);
    }
}

static int SDLCALL run(void *unused)
{
    RECT area = {0};
    (void)unused;
    while (options.repeatable && !film_counts())
        SDL_Delay(1);
    started = film_nanoseconds();
    for (int i = 0; i < step_count && steps[i].seconds < options.seconds; i++) {
        wait_until(steps[i].seconds);
        if (film_runs())
            log_line("step: %s %s, while picture %d is made", steps[i].command, steps[i].text, film_number());
        else
            log_line("step: %s %s", steps[i].command, steps[i].text);
        if (!strcmp(steps[i].command, "listen")) {
            listen();
            break;
        }
        run_step(&steps[i]);
    }
    if (!heard_end)
        wait_until(options.seconds);
    HWND window = display_window();
    if (window) {
        GetClientRect(window, &area);
        log_line("window %ldx%ld", area.right, area.bottom);
    } else {
        log_line("no window");
    }
    take_picture("end", false);
    profile_report();
    sound_report();
    hooks_report();
    if (options.trace)
        trace9_report();
    pointer_report();
    log_line("test run over, %u frames", direct3d_frames());
    log_leave(window ? 0 : 4);
}

void test_run_watch(void *thread)
{
    game_thread = thread;
}

bool test_run_start(void)
{
    if (options.script[0] && !read_script(options.script))
        return false;
    if (options.shots[0] && !SDL_CreateDirectory(options.shots)) {
        log_line("cannot create %s", options.shots);
        return false;
    }
    SDL_Thread *thread = SDL_CreateThread(run, "test run", NULL);
    SDL_DetachThread(thread);
    return thread != NULL;
}
