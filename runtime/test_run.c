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
#include "engine.h"
#include "focus.h"
#include "guest.h"
#include "hooks.h"
#include "input.h"
#include "log.h"
#include "options.h"
#include "settings.h"
#include "quality.h"
#include "pointer.h"
#include "profile.h"
#include "prompts.h"
#include "sound.h"
#include "window.h"

#define MAX_STEPS 256

typedef struct {
    double seconds;
    char command[16];
    char text[128];
    int values[2];
} step_t;

static step_t steps[MAX_STEPS];
static int step_count;
static LARGE_INTEGER started, frequency;
static void *game_thread;

static bool is_command(const char *name)
{
    static const char *const names[] = {"move", "drag", "click", "down", "up", "key", "press", "release", "type", "shot", "profile", "pad", "window_key", "object",
                                        "mount", "focus", "tree", "tremble", "controller", "size", "fullscreen", "choose", "script", "mouse_button", "wheel", "crash", "slow", "quality", "resolution"};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++)
        if (!strcmp(name, names[i]))
            return true;
    return false;
}

static bool read_script(const char *path)
{
    FILE *file;
    char line[256];
    int number = 0;
    if (fopen_s(&file, path, "r")) {
        log_line("cannot read the script %s", path);
        return false;
    }
    while (fgets(line, sizeof line, file)) {
        step_t step = {0};
        number++;
        int count = sscanf_s(line, "%lf %15s %127[^\n]", &step.seconds, step.command, (unsigned)sizeof step.command,
                             step.text, (unsigned)sizeof step.text);
        if (count <= 0)
            continue;
        if (count < 2 || step_count == MAX_STEPS || !is_command(step.command) ||
            (step_count && step.seconds < steps[step_count - 1].seconds)) {
            log_line("%s, line %d is wrong: %s", path, number, line);
            fclose(file);
            return false;
        }
        sscanf_s(step.text, "%i %i", &step.values[0], &step.values[1]);
        steps[step_count++] = step;
    }
    fclose(file);
    return true;
}

static void wait_until(double seconds)
{
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    double left = seconds - (double)(now.QuadPart - started.QuadPart) / (double)frequency.QuadPart;
    if (left > 0)
        Sleep((DWORD)(left * 1000));
}

static void wait_frames(unsigned count)
{
    unsigned target = direct3d_frames() + count;
    for (int i = 0; i < 400 && direct3d_frames() < target; i++)
        Sleep(5);
}

static void take_picture(const char *name)
{
    char path[MAX_PATH];
    if (!options.shots[0])
        return;
    prompts_report();
    snprintf(path, sizeof path, "%s" FOLDER_MARK "%s.bmp", options.shots, name);
    if (!direct3d_request_picture(path))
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
    } else if (!strcmp(command, "press") || !strcmp(command, "release")) {
        input_test_key(value, command[0] == 'p');
    } else if (!strcmp(command, "key")) {
        input_test_key(value, true);
        Sleep(step->values[1] ? (DWORD)step->values[1] : 100);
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
    } else if (!strcmp(command, "crash")) {
        *(volatile int *)guest_pointer(0x10) = value;
    } else if (!strcmp(command, "slow")) {
        quality_test_slow(value);
    } else if (!strcmp(command, "quality") || !strcmp(command, "resolution")) {
        *(command[0] == 'q' ? &settings.quality : &settings.resolution) = value;
        display_picture_changed();
    } else if (!strcmp(command, "mount")) {
        engine_queue(REQUEST_MOUNT, "");
    } else if (!strcmp(command, "focus")) {
        change_focus(value != 0);
    } else if (!strcmp(command, "size")) {
        display_ask_size(value, step->values[1]);
    } else if (!strcmp(command, "fullscreen")) {
        display_ask(value != 0);
    } else if (!strcmp(command, "tremble")) {
        pointer_test_tremble(value != 0);
    } else if (!strcmp(command, "controller")) {
        if (!input_test_controller(step->text))
            log_line("unknown controller: %s", step->text);
    } else if (!strcmp(command, "pad")) {
        char name[32] = "";
        float amount = 0.0f;
        sscanf_s(step->text, "%31s %f", name, (unsigned)sizeof name, &amount);
        if (!input_test_pad(name, amount))
            log_line("unknown button or axis: %s", name);
    } else if (!strcmp(command, "window_key")) {
        LPARAM scan = (LPARAM)scan_of(value) << 16 | 1;
        PostMessageA(display_window(), WM_KEYDOWN, (WPARAM)value, scan);
        Sleep(step->values[1] ? (DWORD)step->values[1] : 100);
        PostMessageA(display_window(), WM_KEYUP, (WPARAM)value, scan | 0xC0000000);
    } else if (!strcmp(command, "profile")) {
        profile_report();
        if (strcmp(step->text, "stop"))
            profile_start(game_thread);
    } else {
        take_picture(step->text);
    }
}

static int SDLCALL run(void *unused)
{
    RECT area = {0};
    (void)unused;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&started);
    for (int i = 0; i < step_count && steps[i].seconds < options.seconds; i++) {
        wait_until(steps[i].seconds);
        log_line("step: %s %s", steps[i].command, steps[i].text);
        run_step(&steps[i]);
    }
    wait_until(options.seconds);
    HWND window = display_window();
    if (window) {
        GetClientRect(window, &area);
        log_line("window %ldx%ld", area.right, area.bottom);
    } else {
        log_line("no window");
    }
    take_picture("end");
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
