#include "script.h"

#include <string.h>

#include "book.h"
#include "column.h"
#include "input.h"
#include "log.h"
#include "menu.h"
#include "trial_page.h"
#include "options.h"
#include "pack_add.h"

#define STEPS 256
#define HOLD 0.08f

typedef struct {
    float seconds;
    char command[16], text[1024];
} step_t;

static step_t steps[STEPS];
static int step_count, next_step;
static char wanted[64], released_pad[24];
static SDL_Scancode released_key;
static float release_at, film_ends;
static int film_pictures;
static Uint64 spent, slowest;
static int frames;

bool script_read(const char *path)
{
    char *text = SDL_LoadFile(path, NULL);
    if (!text) {
        log_line("cannot read the script: %s", SDL_GetError());
        return false;
    }
    for (char *line = text; line && *line && step_count < STEPS;) {
        char *end = strchr(line, '\n');
        if (end)
            *end = 0;
        step_t *step = &steps[step_count];
        step->text[0] = 0;
        if (SDL_sscanf(line, "%f %15s %1023[^\r\n]", &step->seconds, step->command, step->text) >= 2)
            step_count++;
        line = end ? end + 1 : NULL;
    }
    SDL_free(text);
    return true;
}

static void push_key(SDL_Window *window, SDL_Scancode key, bool down)
{
    SDL_Event event = {.key = {.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP, .windowID = SDL_GetWindowID(window),
                               .scancode = key, .key = SDL_GetKeyFromScancode(key, SDL_KMOD_NONE, true), .down = down}};
    SDL_PushEvent(&event);
}

static void push_pointer(SDL_Window *window, float x, float y, SDL_FRect stage, Uint32 type)
{
    float density = SDL_GetWindowPixelDensity(window);
    float px = (stage.x + x * stage.w / 1280.0f) / density, py = (stage.y + y * stage.h / 720.0f) / density;
    SDL_Event event = {.motion = {.type = SDL_EVENT_MOUSE_MOTION, .windowID = SDL_GetWindowID(window), .x = px, .y = py, .xrel = 9}};
    SDL_PushEvent(&event);
    if (type == SDL_EVENT_MOUSE_MOTION)
        return;
    event = (SDL_Event){.button = {.type = type, .windowID = SDL_GetWindowID(window), .button = SDL_BUTTON_LEFT,
                                   .down = type == SDL_EVENT_MOUSE_BUTTON_DOWN, .clicks = 1, .x = px, .y = py}};
    SDL_PushEvent(&event);
}

static void run(SDL_Window *window, const step_t *step, float seconds, SDL_FRect stage)
{
    const char *command = step->command;
    float x = 0.0f, y = 0.0f;
    SDL_sscanf(step->text, "%f %f", &x, &y);
    log_line("step: %s %s", command, step->text);
    if (!strcmp(command, "move")) {
        push_pointer(window, x, y, stage, SDL_EVENT_MOUSE_MOTION);
    } else if (!strcmp(command, "click")) {
        push_pointer(window, x, y, stage, SDL_EVENT_MOUSE_BUTTON_DOWN);
        push_pointer(window, x, y, stage, SDL_EVENT_MOUSE_BUTTON_UP);
    } else if (!strcmp(command, "press") || !strcmp(command, "release")) {
        push_pointer(window, x, y, stage, *command == 'p' ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP);
    } else if (!strcmp(command, "wheel")) {
        SDL_Event event = {.wheel = {.type = SDL_EVENT_MOUSE_WHEEL, .windowID = SDL_GetWindowID(window), .y = x}};
        SDL_PushEvent(&event);
    } else if (!strcmp(command, "key")) {
        released_key = SDL_GetScancodeFromName(step->text);
        release_at = seconds + HOLD;
        push_key(window, released_key, true);
    } else if (!strcmp(command, "type")) {
        SDL_Event event = {.text = {.type = SDL_EVENT_TEXT_INPUT, .windowID = SDL_GetWindowID(window), .text = step->text}};
        SDL_PushEvent(&event);
    } else if (!strcmp(command, "search")) {
        SDL_Event event = {.key = {.type = SDL_EVENT_KEY_DOWN, .windowID = SDL_GetWindowID(window), .scancode = SDL_SCANCODE_F, .mod = SDL_KMOD_LCTRL, .down = true}};
        SDL_PushEvent(&event);
    } else if (!strcmp(command, "pad")) {
        char name[32] = "";
        float value = 1.0f;
        if (SDL_sscanf(step->text, "%31s %f", name, &value) == 1) {
            SDL_strlcpy(released_pad, name, sizeof released_pad);
            release_at = seconds + HOLD;
        }
        if (!input_test_pad(name, value))
            log_line("unknown button or axis: %s", step->text);
    } else if (!strcmp(command, "finger")) {
        float across = 0.5f, down = 0.5f;
        bool touches = SDL_sscanf(step->text, "%*s %f %f", &across, &down) == 2;
        if (!input_test_finger(step->text[0] == 'r', touches, across, down))
            log_line("no touchpad: %s", SDL_GetError());
    } else if (!strcmp(command, "controller")) {
        if (!input_test_controller(step->text))
            log_line("unknown controller: %s", step->text);
    } else if (!strcmp(command, "size")) {
        SDL_SetWindowSize(window, (int)x, (int)y);
    } else if (!strcmp(command, "source")) {
        menu_take_source(step->text);
    } else if (!strcmp(command, "trial")) {
        if (*step->text == 's')
            trial_page_show();
        else if (*step->text == 'f')
            trial_page_test();
        else
            trial_page_measure();
    } else if (!strcmp(command, "import")) {
        column_import((const char *[]){step->text}, 1);
    } else if (!strcmp(command, "pack")) {
        char files[ADD_FILES][1024], *rest = NULL, all[sizeof step->text];
        const char *list[ADD_FILES];
        int count = 0;
        SDL_strlcpy(all, step->text, sizeof all);
        for (char *file = SDL_strtok_r(all, "|", &rest); file && count < ADD_FILES; file = SDL_strtok_r(NULL, "|", &rest)) {
            SDL_strlcpy(files[count], file, sizeof files[count]);
            list[count] = files[count];
            count++;
        }
        book_add_pack(list, count);
    } else if (!strcmp(command, "drop")) {
        const Uint32 type = !strcmp(step->text, "over") ? SDL_EVENT_DROP_BEGIN : !strcmp(step->text, "end") ? SDL_EVENT_DROP_COMPLETE : SDL_EVENT_DROP_FILE;
        SDL_Event event = {.drop = {.type = type, .windowID = SDL_GetWindowID(window), .data = type == SDL_EVENT_DROP_FILE ? step->text : NULL}};
        SDL_PushEvent(&event);
    } else if (!strcmp(command, "export")) {
        column_export(step->text);
    } else if (!strcmp(command, "speed")) {
        log_line("%d frames, %.2f ms each, at most %.2f ms", frames, frames ? (double)spent / frames / 1e6 : 0.0, (double)slowest / 1e6);
        spent = slowest = 0;
        frames = 0;
    } else if (!strcmp(command, "film")) {
        film_ends = seconds + x;
    } else if (!strcmp(command, "shot")) {
        SDL_strlcpy(wanted, step->text, sizeof wanted);
    } else {
        log_line("unknown command %s", command);
    }
}

void script_update(SDL_Window *window, float seconds, SDL_FRect stage)
{
    if (release_at > 0.0f && seconds >= release_at) {
        if (released_key)
            push_key(window, released_key, false);
        if (released_pad[0])
            input_test_pad(released_pad, 0.0f);
        released_key = SDL_SCANCODE_UNKNOWN;
        released_pad[0] = 0;
        release_at = 0.0f;
    }
    if (release_at == 0.0f && next_step < step_count && seconds >= steps[next_step].seconds)
        run(window, &steps[next_step++], seconds, stage);
}

bool script_films(float seconds)
{
    if (film_ends == 0.0f)
        return false;
    if (seconds >= film_ends)
        film_ends = 0.0f;
    else
        SDL_snprintf(wanted, sizeof wanted, "film-%04d", film_pictures++);
    return film_ends != 0.0f;
}

bool script_wants_picture(char *path, size_t size)
{
    if (!wanted[0] || !options.shots[0])
        return false;
    SDL_snprintf(path, size, "%s/%s.bmp", options.shots, wanted);
    wanted[0] = 0;
    return true;
}

void script_frame(Uint64 nanoseconds)
{
    spent += nanoseconds;
    slowest = SDL_max(slowest, nanoseconds);
    frames++;
}
