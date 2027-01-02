#include "controls.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include "system.h"

#include "device.h"
#include "film.h"
#include "gamepad.h"
#include "log.h"
#include "options.h"
#include "mouse.h"
#include "pad_state.h"
#include "pages.h"
#include "settings.h"
#include "touch.h"
#include "watch.h"
#include "words.h"

#define BINDINGS 4
#define WORLD_TIMEOUT 150
#define STICK_STEP 0.55f
#define REPEAT_FIRST 400
#define ON_FOOT 1u
#define ON_HORSE 2u
#define IN_MENUS 4u
#define EVERYWHERE 7u
#define REPEAT_NEXT 130
#define RIDING 500
#define STICK_RESTS 0.25f
#define STEP_FIRST 1000
#define SWIPE_SPEED 700.0f
#define SWIPE_REST 18.0f
#define POINTS_OF_PAD 1640.0f
#define STICK_SPEED 2.0f
#define SCROLL_OF_PAD 1.4f
#define WHEEL_REACH 2.5f
#define STEP_AGAIN 600
#define JUST_CLOSED 400
#define MENU_COMES 1200
#define ESCAPE 0x01
#define SPRINT_ENDS 250
#define LAYOUT 2

typedef struct {
    const char *name;
    uint8_t game_key;
    const char *keyboard;
    const char *controller;
    SDL_Scancode keys[BINDINGS];
    int inputs[BINDINGS];
} function_t;

typedef struct {
    uint8_t directinput;
    uint8_t scancode;
} key_pair_t;

enum { JUMP = 4, BRAKE = 5, MENU = 12, CLICK = 13, CAMERA, SPRINT, CANCEL, MAP, WINDOWS, PREVIOUS, NEXT, BEHIND, WHEEL, FASTER, SLOWER, KEEP_SPRINT, FIRST_SHORTCUT, FUNCTIONS = FIRST_SHORTCUT + SHORTCUTS };

pad_state_t pad_state;

static function_t functions[FUNCTIONS] = {
    {"forward", 0x11, "W", "", {0}, {0}},         {"back", 0x1F, "S", "", {0}, {0}},
    {"left", 0x1E, "A", "", {0}, {0}},            {"right", 0x20, "D", "", {0}, {0}},
    {"jump", 0x39, "Space", "south, east", {0}, {0}},    {"brake", 0x2D, "X", "west", {0}, {0}},
    {"forward_2", 0xC8, "Up", "", {0}, {0}},      {"back_2", 0xD0, "Down", "", {0}, {0}},
    {"left_2", 0xCB, "Left", "", {0}, {0}},       {"right_2", 0xCD, "Right", "", {0}, {0}},
    {"jump_2", 0x52, "Keypad 0", "", {0}, {0}},   {"brake_2", 0x4F, "Keypad 1", "", {0}, {0}},
    {"menu", 0x01, "Escape", "start", {0}, {0}},  {"click", 0, "", "south", {0}, {0}},
    {"camera", 0, "", "", {0}, {0}},              {"sprint", 0x2A, "Left Shift", "right_trigger", {0}, {0}},
    {"cancel", 0, "", "east", {0}, {0}},          {"map", 0x32, "M", "back", {0}, {0}},
    {"windows", 0, "", "north", {0}, {0}},        {"previous", 0, "", "left_shoulder", {0}, {0}},
    {"next", 0, "", "right_shoulder", {0}, {0}},  {"behind", 0, "C", "right_stick", {0}, {0}},
    {"wheel", 0, "", "left_shoulder", {0}, {0}},  {"faster", 0, "", "right_trigger", {0}, {0}},
    {"slower", 0, "", "left_trigger", {0}, {0}},  {"keep_sprint", 0, "", "left_stick", {0}, {0}},
    {"bag", 0, "I", "", {0}, {0}},
    {"rider", 0, "R", "", {0}, {0}},              {"horse", 0, "H", "", {0}, {0}},
    {"quests", 0, "J", "", {0}, {0}},             {"medals", 0, "K", "", {0}, {0}},
    {"help", 0, "F1", "", {0}, {0}},              {"save", 0, "F5", "", {0}, {0}},
    {"textures", 0, "F6", "", {0}, {0}},          {"reload_textures", 0, "F8", "", {0}, {0}},
    {"old_picture", 0, "F4", "", {0}, {0}},       {"show_frame_rate", 0, "F3", "", {0}, {0}},
    {"filter", 0, "F7", "", {0}, {0}},            {"photo", 0, "F12", "", {0}, {0}},
};

static bool has_button(int function)
{
    return function == JUMP || function == BRAKE || function == MENU || function == CLICK ||
           function >= SPRINT;
}

static const key_pair_t key_pairs[] = {
    {0x01, SDL_SCANCODE_ESCAPE}, {0x02, SDL_SCANCODE_1}, {0x03, SDL_SCANCODE_2}, {0x04, SDL_SCANCODE_3},
    {0x05, SDL_SCANCODE_4}, {0x06, SDL_SCANCODE_5}, {0x07, SDL_SCANCODE_6}, {0x08, SDL_SCANCODE_7},
    {0x09, SDL_SCANCODE_8}, {0x0A, SDL_SCANCODE_9}, {0x0B, SDL_SCANCODE_0}, {0x0C, SDL_SCANCODE_MINUS},
    {0x0D, SDL_SCANCODE_EQUALS}, {0x0E, SDL_SCANCODE_BACKSPACE}, {0x0F, SDL_SCANCODE_TAB}, {0x10, SDL_SCANCODE_Q},
    {0x11, SDL_SCANCODE_W}, {0x12, SDL_SCANCODE_E}, {0x13, SDL_SCANCODE_R}, {0x14, SDL_SCANCODE_T},
    {0x15, SDL_SCANCODE_Y}, {0x16, SDL_SCANCODE_U}, {0x17, SDL_SCANCODE_I}, {0x18, SDL_SCANCODE_O},
    {0x19, SDL_SCANCODE_P}, {0x1A, SDL_SCANCODE_LEFTBRACKET}, {0x1B, SDL_SCANCODE_RIGHTBRACKET},
    {0x1C, SDL_SCANCODE_RETURN}, {0x1D, SDL_SCANCODE_LCTRL}, {0x1E, SDL_SCANCODE_A}, {0x1F, SDL_SCANCODE_S},
    {0x20, SDL_SCANCODE_D}, {0x21, SDL_SCANCODE_F}, {0x22, SDL_SCANCODE_G}, {0x23, SDL_SCANCODE_H},
    {0x24, SDL_SCANCODE_J}, {0x25, SDL_SCANCODE_K}, {0x26, SDL_SCANCODE_L}, {0x27, SDL_SCANCODE_SEMICOLON},
    {0x28, SDL_SCANCODE_APOSTROPHE}, {0x29, SDL_SCANCODE_GRAVE}, {0x2A, SDL_SCANCODE_LSHIFT},
    {0x2B, SDL_SCANCODE_BACKSLASH}, {0x2C, SDL_SCANCODE_Z}, {0x2D, SDL_SCANCODE_X}, {0x2E, SDL_SCANCODE_C},
    {0x2F, SDL_SCANCODE_V}, {0x30, SDL_SCANCODE_B}, {0x31, SDL_SCANCODE_N}, {0x32, SDL_SCANCODE_M},
    {0x33, SDL_SCANCODE_COMMA}, {0x34, SDL_SCANCODE_PERIOD}, {0x35, SDL_SCANCODE_SLASH},
    {0x36, SDL_SCANCODE_RSHIFT}, {0x37, SDL_SCANCODE_KP_MULTIPLY}, {0x38, SDL_SCANCODE_LALT},
    {0x39, SDL_SCANCODE_SPACE}, {0x3A, SDL_SCANCODE_CAPSLOCK}, {0x3B, SDL_SCANCODE_F1}, {0x3C, SDL_SCANCODE_F2},
    {0x3D, SDL_SCANCODE_F3}, {0x3E, SDL_SCANCODE_F4}, {0x3F, SDL_SCANCODE_F5}, {0x40, SDL_SCANCODE_F6},
    {0x41, SDL_SCANCODE_F7}, {0x42, SDL_SCANCODE_F8}, {0x43, SDL_SCANCODE_F9}, {0x44, SDL_SCANCODE_F10},
    {0x45, SDL_SCANCODE_NUMLOCKCLEAR}, {0x46, SDL_SCANCODE_SCROLLLOCK}, {0x47, SDL_SCANCODE_KP_7},
    {0x48, SDL_SCANCODE_KP_8}, {0x49, SDL_SCANCODE_KP_9}, {0x4A, SDL_SCANCODE_KP_MINUS}, {0x4B, SDL_SCANCODE_KP_4},
    {0x4C, SDL_SCANCODE_KP_5}, {0x4D, SDL_SCANCODE_KP_6}, {0x4E, SDL_SCANCODE_KP_PLUS}, {0x4F, SDL_SCANCODE_KP_1},
    {0x50, SDL_SCANCODE_KP_2}, {0x51, SDL_SCANCODE_KP_3}, {0x52, SDL_SCANCODE_KP_0}, {0x53, SDL_SCANCODE_KP_PERIOD},
    {0x56, SDL_SCANCODE_NONUSBACKSLASH}, {0x57, SDL_SCANCODE_F11}, {0x58, SDL_SCANCODE_F12},
    {0x9C, SDL_SCANCODE_KP_ENTER}, {0x9D, SDL_SCANCODE_RCTRL}, {0xB5, SDL_SCANCODE_KP_DIVIDE},
    {0xB8, SDL_SCANCODE_RALT}, {0xC7, SDL_SCANCODE_HOME}, {0xC8, SDL_SCANCODE_UP}, {0xC9, SDL_SCANCODE_PAGEUP},
    {0xCB, SDL_SCANCODE_LEFT}, {0xCD, SDL_SCANCODE_RIGHT}, {0xCF, SDL_SCANCODE_END}, {0xD0, SDL_SCANCODE_DOWN},
    {0xD1, SDL_SCANCODE_PAGEDOWN}, {0xD2, SDL_SCANCODE_INSERT}, {0xD3, SDL_SCANCODE_DELETE},
};

static char *trim(char *text)
{
    while (*text == ' ' || *text == '\t')
        text++;
    size_t length = strlen(text);
    while (length && strchr(" \t\r\n", text[length - 1]))
        text[--length] = 0;
    return text;
}

static bool is_mouse_key(SDL_Scancode key)
{
    return key >= MOUSE_KEY + FIRST_MOUSE_KEY && key <= MOUSE_KEY + LAST_MOUSE_KEY;
}

static SDL_Scancode key_from_name(const char *name)
{
    int button;
    if (SDL_sscanf(name, "Mouse %d", &button) == 1 && is_mouse_key(MOUSE_KEY + button))
        return MOUSE_KEY + button;
    return SDL_GetScancodeFromName(name);
}

static const char *key_name(SDL_Scancode key)
{
    static char name[16];
    if (!is_mouse_key(key))
        return SDL_GetScancodeName(key);
    SDL_snprintf(name, sizeof name, "Mouse %d", key - MOUSE_KEY);
    return name;
}

static bool bind(function_t *function, bool controller, const char *list)
{
    char copy[128];
    int count = 0;
    bool ok = true;
    SDL_strlcpy(copy, list, sizeof copy);
    if (controller)
        memset(function->inputs, 0, sizeof function->inputs);
    else
        memset(function->keys, 0, sizeof function->keys);
    for (char *rest = copy, *part; rest && count < BINDINGS;) {
        part = rest;
        rest = strchr(rest, ',');
        if (rest)
            *rest++ = 0;
        part = trim(part);
        if (!*part)
            continue;
        if (controller)
            ok &= (function->inputs[count] = gamepad_input(part)) != 0;
        else
            ok &= (function->keys[count] = key_from_name(part)) != SDL_SCANCODE_UNKNOWN;
        count++;
    }
    return ok;
}

bool controls_folder(char *folder, size_t size)
{
    if (options.user[0]) {
        SDL_strlcpy(folder, options.user, size);
        return true;
    }
    char *own = SDL_GetPrefPath(NULL, "Season Riders Recompiled");
    if (!own)
        return false;
    SDL_strlcpy(folder, own, size);
    SDL_free(own);
    size_t length = strlen(folder);
    if (length && (folder[length - 1] == '\\' || folder[length - 1] == '/'))
        folder[length - 1] = 0;
    return true;
}

static bool settings_path(char *path, size_t size)
{
    if (!controls_folder(path, size))
        return false;
    SDL_strlcat(path, "/controls.ini", size);
    return true;
}

static void write_bindings(SDL_IOStream *file, const function_t *function, bool controller)
{
    const char *separator = "";
    SDL_IOprintf(file, "%s =", function->name);
    for (int k = 0; k < BINDINGS; k++) {
        const char *name = controller ? (function->inputs[k] ? gamepad_input_name(function->inputs[k]) : NULL)
                                      : (function->keys[k] ? key_name(function->keys[k]) : NULL);
        if (!name)
            continue;
        SDL_IOprintf(file, "%s %s", separator, name);
        separator = ",";
    }
    SDL_IOprintf(file, "\n");
}

static void write_setting(void *file, const char *name, const char *value)
{
    SDL_IOprintf(file, "%s = %s\n", name, value);
}

void controls_save(void)
{
    char path[1024];
    SDL_IOStream *file = settings_path(path, sizeof path) ? SDL_IOFromFile(path, "w") : NULL;
    if (!file) {
        log_line("the settings cannot be saved: %s", SDL_GetError());
        return;
    }
    SDL_IOprintf(file, "# Several keys or buttons for one function are separated by commas.\n\n[keyboard]\n");
    for (int i = 0; i < FUNCTIONS; i++)
        write_bindings(file, &functions[i], false);
    SDL_IOprintf(file, "\n[controller]\n");
    for (int i = 0; i < FUNCTIONS; i++)
        if (has_button(i))
            write_bindings(file, &functions[i], true);
    SDL_IOprintf(file, "layout = %d\n", LAYOUT);
    write_setting(file, "swap_sticks", settings.swap_sticks ? "on" : "off");
    write_setting(file, "vibration", gamepad_vibration ? "on" : "off");
    SDL_IOprintf(file, "\n[game]\n");
    settings_write(write_setting, file);
    SDL_CloseIO(file);
}

static bool knows_gaits;
static int layout;

static void read_line(char *line, bool controller, bool game, int number)
{
    char *value = strchr(line, '=');
    if (!value)
        return;
    *value++ = 0;
    line = trim(line);
    value = trim(value);
    if (game) {
        if (!settings_read(line, value))
            log_line("controls.ini, line %d: unknown setting \"%s\"", number, line);
        return;
    }
    if (controller && !strcmp(line, "vibration")) {
        gamepad_vibration = strcmp(value, "off") != 0;
        return;
    }
    if (controller && !strcmp(line, "layout")) {
        layout = SDL_atoi(value);
        return;
    }
    if (controller && !strcmp(line, "swap_sticks")) {
        settings.swap_sticks = !strcmp(value, "on");
        return;
    }
    const char *name = strcmp(line, "winter_mood") ? line : "filter";
    for (int i = 0; i < FUNCTIONS; i++) {
        if (strcmp(name, functions[i].name) || (controller && !has_button(i)))
            continue;
        knows_gaits |= controller && i == FASTER;
        if (!bind(&functions[i], controller, value))
            log_line("controls.ini, line %d: unknown key or button in \"%s\"", number, value);
        return;
    }
    log_line("controls.ini, line %d: unknown function \"%s\"", number, line);
}

static void free_trigger_for_gaits(void)
{
    function_t *brake = &functions[BRAKE];
    if (!knows_gaits && brake->inputs[0] == gamepad_input("right_trigger") && !brake->inputs[1])
        bind(brake, true, brake->controller);
}

static void jump_with_click(void)
{
    function_t *jump = &functions[JUMP];
    int click = functions[CLICK].inputs[0];
    if (layout >= LAYOUT || jump->inputs[0] != gamepad_input("east") || jump->inputs[1] || !click || click == jump->inputs[0])
        return;
    jump->inputs[1] = jump->inputs[0];
    jump->inputs[0] = click;
}

void controls_load(void)
{
    char path[1024];
    knows_gaits = false;
    layout = 0;
    for (int i = 0; i < FUNCTIONS; i++) {
        bind(&functions[i], false, functions[i].keyboard);
        bind(&functions[i], true, functions[i].controller);
    }
    if (!settings_path(path, sizeof path))
        return;
    char *text = SDL_LoadFile(path, NULL);
    if (!text) {
        controls_save();
        return;
    }
    bool controller = false, game = false;
    int number = 0;
    for (char *line = text, *next; line; line = next) {
        next = strchr(line, '\n');
        if (next)
            *next++ = 0;
        number++;
        line = trim(line);
        if (*line == '[') {
            controller = !strcmp(line, "[controller]");
            game = !strcmp(line, "[game]");
        } else if (*line && *line != '#') {
            read_line(line, controller, game, number);
        }
    }
    SDL_free(text);
    free_trigger_for_gaits();
    jump_with_click();
    log_line("controls from %s", path);
}

SDL_Scancode controls_scancode(int directinput_code)
{
    for (size_t i = 0; i < SDL_arraysize(key_pairs); i++)
        if (key_pairs[i].directinput == directinput_code)
            return key_pairs[i].scancode;
    return SDL_SCANCODE_UNKNOWN;
}

static bool is_game_key(uint8_t key)
{
    for (int i = 0; i < FUNCTIONS; i++)
        if (functions[i].game_key == key)
            return true;
    return false;
}

bool pad_state_riding(void)
{
    return (uint32_t)(film_ticks() - pad_state.ridden_seen) < RIDING;
}

static float curve(float value)
{
    return value * fabsf(value);
}

static bool any_input(const function_t *function)
{
    for (int k = 0; k < BINDINGS; k++)
        if (function->inputs[k] && gamepad_pressed(function->inputs[k]))
            return true;
    return false;
}

static bool any_key(const function_t *function, const bool *pressed)
{
    for (int k = 0; k < BINDINGS; k++)
        if (function->keys[k] && pressed[function->keys[k]])
            return true;
    return false;
}

static unsigned held(unsigned frames, int function)
{
    return any_input(&functions[function]) ? frames + 1 : 0;
}

static unsigned stepped(int function, Uint64 *again, bool *down)
{
    bool pressed = any_input(&functions[function]), first = pressed && !*down;
    Uint64 now = film_ticks();
    *down = pressed;
    if (!pressed || (!first && now < *again))
        return 0;
    *again = now + (first ? STEP_FIRST : STEP_AGAIN);
    return first ? 1 : 2;
}

static void read_gaits(void)
{
    static Uint64 again[2];
    static bool down[2];
    pad_state.faster = stepped(FASTER, &again[0], &down[0]);
    pad_state.slower = stepped(SLOWER, &again[1], &down[1]);
    pad_state.slows = down[1];
}

const char *controls_input(control_t control)
{
    static const int places[] = {CLICK, CANCEL, PREVIOUS, NEXT, WINDOWS, MENU, WHEEL, FASTER, SLOWER, SPRINT, BEHIND, MAP};
    return gamepad_input_name(functions[places[control]].inputs[0]);
}

static bool keeps_sprint(float x, float y)
{
    static bool keeps, was_down;
    static Uint64 moved;
    bool down = any_input(&functions[KEEP_SPRINT]), pressed = down && !was_down;
    Uint64 now = film_ticks();
    was_down = down;
    if (hypotf(x, y) > STICK_RESTS)
        moved = now;
    if (now - moved > SPRINT_ENDS || pad_state_riding())
        keeps = false;
    else if (pressed)
        keeps = !keeps;
    return keeps;
}

static int direction(float stick, const char *less, const char *more)
{
    int pad = gamepad_pressed(gamepad_input(more)) - gamepad_pressed(gamepad_input(less));
    return pad ? pad : (stick > STICK_STEP) - (stick < -STICK_STEP);
}

typedef struct {
    int x, y;
    Uint64 again;
} steps_t;

static void step(steps_t *last, int x, int y, navigation_t *navigation)
{
    Uint64 now = film_ticks();
    if (y)
        x = 0;
    if (x != last->x || y != last->y || ((x || y) && now >= last->again)) {
        last->again = now + (x == last->x && y == last->y ? REPEAT_NEXT : REPEAT_FIRST);
        navigation->x = x;
        navigation->y = y;
    }
    last->x = x;
    last->y = y;
}

static void read_menu_keys(const bool *pressed, navigation_t *navigation)
{
    static steps_t last;
    static bool confirming = true;
    bool possible = !options.original && !pad_state.in_use && focus_fills_screen() && !pages_open();
    bool alone = !pressed[SDL_SCANCODE_LALT] && !pressed[SDL_SCANCODE_RALT];
    bool confirm = pressed[SDL_SCANCODE_RETURN] || pressed[SDL_SCANCODE_KP_ENTER];
    navigation_t found = {0};
    step(&last, pressed[SDL_SCANCODE_RIGHT] - pressed[SDL_SCANCODE_LEFT], pressed[SDL_SCANCODE_DOWN] - pressed[SDL_SCANCODE_UP], &found);
    found.confirm = confirm && !confirming && alone;
    confirming = confirm;
    if (!possible) {
        pad_state.by_keys = false;
        return;
    }
    if (pad_state.by_keys) {
        navigation->x = found.x;
        navigation->y = found.y;
        navigation->confirm = found.confirm;
    } else if (found.y || ((found.x || found.confirm) && !focus_wants_text())) {
        device_menu_keys(film_ticks());
        navigation->y = found.y;
    }
}

static touchpad_t touchpads[TOUCH_SIDES];

static void read_touchpads(void)
{
    for (int side = 0; side < TOUCH_SIDES; side++)
        gamepad_touchpad(settings.swap_sticks ? TOUCH_SIDES - 1 - side : side, &touchpads[side]);
}

static void edge_of_touchpad(int *x, int *y)
{
    *x = *y = 0;
    if (touchpads[TOUCH_LEFT].pressed)
        touch_edge(&touchpads[TOUCH_LEFT], x, y);
}

static void step_by_touch(bool possible, navigation_t *navigation)
{
    static const touchpad_t lifted = {0};
    int x, y;
    touch_step(TOUCH_LEFT, possible ? &touchpads[TOUCH_LEFT] : &lifted, &x, &y);
    if (!x && !y)
        return;
    navigation->x = x;
    navigation->y = y;
}

static void read_navigation(float stick_x, float stick_y, bool by_touch, navigation_t *navigation)
{
    static steps_t last;
    static bool confirming, cancelling, changing, finishing, switching;
    int edge_x, edge_y;
    edge_of_touchpad(&edge_x, &edge_y);
    int x = edge_x ? edge_x : direction(stick_x, "dpad_left", "dpad_right"), y = edge_y ? edge_y : direction(stick_y, "dpad_up", "dpad_down");
    bool confirm = any_input(&functions[CLICK]) || (by_touch && touchpads[TOUCH_RIGHT].pressed), cancel = any_input(&functions[CANCEL]);
    bool change = any_input(&functions[WINDOWS]), done = any_input(&functions[MENU]);
    bool other = gamepad_pressed(gamepad_input(FOCUS_OTHER));
    step(&last, x, y, navigation);
    navigation->confirm = confirm && !confirming;
    navigation->cancel = cancel && !cancelling;
    navigation->change = change && !changing;
    navigation->done = done && !finishing;
    navigation->other = other && !switching;
    navigation->holds_cancel = cancel;
    confirming = confirm;
    cancelling = cancel;
    changing = change;
    finishing = done;
    switching = other;
}

static float scroll_by_touch(float seconds)
{
    float across, down;
    touch_move(TOUCH_RIGHT, &touchpads[TOUCH_RIGHT], &across, &down);
    return -down * SCROLL_OF_PAD / seconds;
}

static void add_swipe(bool in_world, bool by_touch)
{
    static float rest_x, rest_y, before = 0.016f;
    static Uint64 last;
    float x, y, across = 0.0f, down = 0.0f;
    Uint64 now = film_nanoseconds();
    float seconds = SDL_clamp((float)(now - last) / 1e9f, 0.001f, 0.1f), part = SDL_min(seconds * SWIPE_REST, 1.0f);
    float counted = pad_state_riding() ? seconds : before;
    before = seconds;
    last = now;
    mouse_swiped(!in_world, &x, &y);
    if (by_touch)
        touch_move(TOUCH_RIGHT, &touchpads[TOUCH_RIGHT], &across, &down);
    else if (!pages_open())
        touch_move(TOUCH_RIGHT, &(touchpad_t){0}, &across, &down);
    touch_glide(in_world ? seconds : 1.0f, &across, &down);
    if (!in_world) {
        rest_x = rest_y = 0.0f;
        return;
    }
    rest_x += x;
    rest_y += y;
    x = rest_x * part + across * POINTS_OF_PAD;
    y = rest_y * part - down * POINTS_OF_PAD;
    rest_x = fabsf(rest_x) < 0.1f ? 0.0f : rest_x * (1.0f - part);
    rest_y = fabsf(rest_y) < 0.1f ? 0.0f : rest_y * (1.0f - part);
    pad_state.camera_x += x / counted / SWIPE_SPEED * settings_swipe_factor();
    pad_state.camera_y -= y / counted / SWIPE_SPEED * settings_swipe_factor() * (settings.invert_camera ? -1.0f : 1.0f);
}

static float since_last_frame(void)
{
    static Uint64 last;
    Uint64 now = film_nanoseconds();
    float seconds = SDL_clamp((float)(now - last) / 1e9f, 0.001f, 0.1f);
    last = now;
    return seconds;
}

static void point_in_wheel(wheel_input_t *wheel)
{
    int across = gamepad_pressed(gamepad_input("dpad_right")) - gamepad_pressed(gamepad_input("dpad_left"));
    int down = gamepad_pressed(gamepad_input("dpad_down")) - gamepad_pressed(gamepad_input("dpad_up"));
    if (across || down) {
        wheel->x = (float)across;
        wheel->y = (float)down;
    }
    for (int side = 0; side < TOUCH_SIDES && !across && !down; side++) {
        if (!touchpads[side].down)
            continue;
        wheel->x = (touchpads[side].x - 0.5f) * WHEEL_REACH;
        wheel->y = (touchpads[side].y - 0.5f) * WHEEL_REACH;
    }
}

static bool world_is_there(void)
{
    static uint32_t seen, noticed;
    uint32_t now = (uint32_t)film_ticks();
    if (seen != (uint32_t)pad_state.world_seen)
        noticed = now;
    seen = (uint32_t)pad_state.world_seen;
    return seen && now - noticed < WORLD_TIMEOUT;
}

static void read_pad(controls_state_t *state)
{
    float left_x, left_y, right_x, right_y;
    bool in_world = world_is_there();
    gamepad_update();
    gamepad_stick(settings.swap_sticks, &left_x, &left_y);
    gamepad_stick(!settings.swap_sticks, &right_x, &right_y);
    read_touchpads();
    pad_state.jump = held(pad_state.jump, JUMP);
    pad_state.clicks = any_input(&functions[CLICK]);
    pad_state.brake = held(pad_state.brake, BRAKE);
    pad_state.menu = held(pad_state.menu, MENU);
    pad_state.sprint = keeps_sprint(left_x, left_y) || any_input(&functions[SPRINT]);
    pad_state.behind = any_input(&functions[BEHIND]) || touchpads[TOUCH_RIGHT].pressed ? pad_state.behind + 1 : 0;
    read_gaits();
    if (gamepad_touched())
        device_pad_touched(film_ticks());
    pad_state.move_x = left_x;
    pad_state.move_y = -left_y;
    pad_state.camera_x = curve(right_x) * settings_camera_factor() * STICK_SPEED;
    pad_state.camera_y = curve(right_y) * settings_camera_factor() * STICK_SPEED * (settings.invert_camera ? -1.0f : 1.0f);
    state->in_world = in_world;
    bool captured = pages_open() || focus_fills_screen(), walking = in_world && !captured;
    if (!walking)
        watch_camera("menu", 0.0f, (float[3]){0}, (float[3]){0});
    static bool still_walking;
    static Uint64 captured_at;
    still_walking = (walking || still_walking) && max(fabsf(left_x), fabsf(left_y)) > STICK_RESTS;
    bool by_touch = !in_world || captured, scrolls = pages_open();
    read_navigation(walking || still_walking ? 0.0f : left_x, walking || still_walking ? 0.0f : left_y, by_touch, &state->navigation);
    step_by_touch(by_touch, &state->navigation);
    state->pages = (page_buttons_t){any_input(&functions[MAP]), any_input(&functions[WINDOWS]),
                                    any_input(&functions[PREVIOUS]), any_input(&functions[NEXT])};
    state->navigation.scroll = scrolls ? right_y + scroll_by_touch(since_last_frame()) : right_y;
    if (captured) {
        pad_state.move_x = pad_state.move_y = pad_state.camera_x = pad_state.camera_y = 0.0f;
        if (pad_state.jump)
            pad_state.jump = 2;
        pad_state.behind = pad_state.faster = pad_state.slower = 0;
        if (pad_state.brake)
            pad_state.brake = 2;
        captured_at = film_ticks();
    } else if (pad_state.jump && film_ticks() - captured_at < JUST_CLOSED) {
        pad_state.jump = 2;
    }
    state->pad_click = any_input(&functions[CLICK]) || (by_touch && touchpads[TOUCH_RIGHT].pressed);
    state->wheel = (wheel_input_t){any_input(&functions[WHEEL]), any_input(&functions[CANCEL]), right_x, right_y};
    point_in_wheel(&state->wheel);
    static bool used_for_wheel;
    used_for_wheel = wheel_open() || (used_for_wheel && hypotf(right_x, right_y) > STICK_RESTS);
    if (used_for_wheel)
        pad_state.camera_x = pad_state.camera_y = 0.0f;
    add_swipe(walking, walking && !wheel_open());
    if (!wheel_open())
        return;
    pad_state.jump = pad_state.jump ? 2 : 0;
    pad_state.behind = 0;
    state->navigation = (navigation_t){0};
    state->pages = (page_buttons_t){0};
    state->pad_click = false;
}

static void open_menu_once(controls_state_t *state)
{
    static bool was_down, ignored;
    static Uint64 opened;
    bool down = state->menu || state->keys[ESCAPE];
    Uint64 now = film_ticks();
    if (!state->in_world)
        opened = 0;
    if (down && !was_down) {
        ignored = opened && now - opened < MENU_COMES;
        if (!ignored && state->in_world)
            opened = now;
    }
    was_down = down;
    if (!down || !ignored)
        return;
    state->menu = false;
    state->keys[ESCAPE] = 0;
    pad_state.menu = 2;
}

static const bool *without_doubles(const bool *pressed)
{
    static const SDL_Scancode doubled[] = {SDL_SCANCODE_RETURN, SDL_SCANCODE_KP_ENTER, SDL_SCANCODE_ESCAPE, SDL_SCANCODE_TAB, SDL_SCANCODE_SPACE, SDL_SCANCODE_BACKSPACE,
                                           SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_PAGEUP, SDL_SCANCODE_PAGEDOWN,
                                           SDL_SCANCODE_LSHIFT, SDL_SCANCODE_RSHIFT, SDL_SCANCODE_LCTRL, SDL_SCANCODE_RCTRL, SDL_SCANCODE_LALT, SDL_SCANCODE_RALT};
    static bool counted[SDL_SCANCODE_COUNT];
    memcpy(counted, pressed, sizeof counted);
    for (size_t i = 0; i < SDL_arraysize(doubled); i++)
        counted[doubled[i]] &= !device_ignores(doubled[i]);
    return counted;
}

void controls_read(const bool *pressed, bool focused, controls_state_t *state)
{
    memset(state, 0, sizeof *state);
    if (!focused) {
        pad_state = (pad_state_t){.world_seen = pad_state.world_seen, .ridden_seen = pad_state.ridden_seen,
                                 .in_use = pad_state.in_use, .by_keys = pad_state.by_keys, .standing = pad_state.standing, .stopped = pad_state.stopped};
        return;
    }
    read_pad(state);
    device_keys(film_ticks(), pressed);
    pressed = without_doubles(pressed);
    for (int i = 0; i < FUNCTIONS; i++)
        if (functions[i].game_key && any_key(&functions[i], pressed))
            state->keys[functions[i].game_key] = 0x80;
    state->click = any_key(&functions[CLICK], pressed);
    state->navigation.holds_key = any_key(&functions[JUMP], pressed);
    read_menu_keys(pressed, &state->navigation);
    state->camera = any_key(&functions[CAMERA], pressed);
    pad_state.mount = pressed[SDL_SCANCODE_F9];
    if (any_key(&functions[BEHIND], pressed))
        pad_state.behind = 1;
    for (int i = 0; i < SHORTCUTS; i++)
        state->shortcuts[i] = any_key(&functions[FIRST_SHORTCUT + i], pressed) || any_input(&functions[FIRST_SHORTCUT + i]);
    state->menu = pad_state.menu || any_key(&functions[MENU], pressed);
    for (size_t i = 0; i < SDL_arraysize(key_pairs); i++)
        if (pressed[key_pairs[i].scancode] && !is_game_key(key_pairs[i].directinput))
            state->keys[key_pairs[i].directinput] = 0x80;
    if (!options.original)
        open_menu_once(state);
}

static const struct {
    const char *name;
    int function;
    unsigned where;
} changeable[] = {
    {"forward", 0, ON_FOOT | ON_HORSE},  {"back", 1, ON_FOOT | ON_HORSE},
    {"left", 2, ON_FOOT | ON_HORSE},     {"right", 3, ON_FOOT | ON_HORSE},
    {"jump", JUMP, ON_FOOT | ON_HORSE},  {"brake", BRAKE, ON_HORSE},
    {"sprint", SPRINT, ON_FOOT},         {"menu", MENU, EVERYWHERE},
    {"map", MAP, EVERYWHERE},            {"click", CLICK, EVERYWHERE},
    {"cancel", CANCEL, IN_MENUS},        {"windows", WINDOWS, EVERYWHERE},
    {"previous", PREVIOUS, IN_MENUS},    {"next", NEXT, IN_MENUS},
    {"behind", BEHIND, ON_FOOT | ON_HORSE}, {"wheel", WHEEL, ON_FOOT | ON_HORSE},
    {"faster", FASTER, ON_HORSE},        {"slower", SLOWER, ON_HORSE},
    {"keep_sprint", KEEP_SPRINT, ON_FOOT},
    {"bag", FIRST_SHORTCUT, ON_FOOT | ON_HORSE},        {"rider", FIRST_SHORTCUT + 1, ON_FOOT | ON_HORSE},
    {"horse", FIRST_SHORTCUT + 2, ON_FOOT | ON_HORSE},  {"quests", FIRST_SHORTCUT + 3, ON_FOOT | ON_HORSE},
    {"medals", FIRST_SHORTCUT + 4, ON_FOOT | ON_HORSE}, {"help", FIRST_SHORTCUT + 5, ON_FOOT | ON_HORSE},
    {"save", FIRST_SHORTCUT + 6, ON_FOOT | ON_HORSE},   {"textures", FIRST_SHORTCUT + 7, EVERYWHERE},
    {"reload_textures", FIRST_SHORTCUT + 8, EVERYWHERE}, {"old_picture", FIRST_SHORTCUT + 9, EVERYWHERE},
    {"show_frame_rate", FIRST_SHORTCUT + 10, EVERYWHERE}, {"filter", FIRST_SHORTCUT + 11, EVERYWHERE},
    {"photo", FIRST_SHORTCUT + 12, EVERYWHERE},
};

static int find_changeable(const char *name)
{
    for (int i = 0; i < (int)SDL_arraysize(changeable); i++)
        if (!strcmp(changeable[i].name, name))
            return i;
    return -1;
}

static const char *name_of(SDL_Scancode key)
{
    static char mouse[32];
    if (is_mouse_key(key)) {
        SDL_snprintf(mouse, sizeof mouse, "%s %d", word(WORD_MOUSE), key - MOUSE_KEY);
        return mouse;
    }
    const char *text = key ? SDL_GetKeyName(SDL_GetKeyFromScancode(key, SDL_KMOD_NONE, false)) : "";
    return *text ? text : key ? SDL_GetScancodeName(key) : "-";
}

const char *controls_key_name(const char *name)
{
    int number = find_changeable(name);
    return name_of(number < 0 ? 0 : functions[changeable[number].function].keys[0]);
}

static function_t usual_of(int number)
{
    function_t usual = functions[number];
    bind(&usual, false, usual.keyboard);
    bind(&usual, true, usual.controller);
    return usual;
}

const char *controls_usual_key_name(const char *name)
{
    int number = find_changeable(name);
    if (number < 0)
        return NULL;
    function_t usual = usual_of(changeable[number].function);
    return usual.keys[0] == functions[changeable[number].function].keys[0] ? NULL : name_of(usual.keys[0]);
}

bool controls_use_key(int key)
{
    for (int i = 0; i < FUNCTIONS; i++)
        for (size_t k = 0; k < SDL_arraysize(functions[i].keys); k++)
            if ((int)functions[i].keys[k] == key)
                return true;
    return false;
}

bool controls_are_usual(bool controller)
{
    for (int i = 0; i < FUNCTIONS; i++) {
        function_t usual = usual_of(i);
        if (controller ? memcmp(usual.inputs, functions[i].inputs, sizeof usual.inputs) : memcmp(usual.keys, functions[i].keys, sizeof usual.keys))
            return false;
    }
    return true;
}

void controls_make_usual(bool controller)
{
    for (int i = 0; i < FUNCTIONS; i++)
        bind(&functions[i], controller, controller ? functions[i].controller : functions[i].keyboard);
    controls_save();
}

static const struct {
    SDL_Keycode key;
    const char *picture;
} key_pictures[] = {
    {SDLK_SPACE, "space"}, {SDLK_ESCAPE, "escape"}, {SDLK_RETURN, "enter"}, {SDLK_TAB, "tab"},
    {SDLK_BACKSPACE, "backspace"}, {SDLK_CAPSLOCK, "capslock"}, {SDLK_LSHIFT, "shift"}, {SDLK_RSHIFT, "shift"},
    {SDLK_LCTRL, "ctrl"}, {SDLK_RCTRL, "ctrl"}, {SDLK_LALT, "alt"}, {SDLK_RALT, "alt"}, {SDLK_LGUI, "win"},
    {SDLK_UP, "arrow_up"}, {SDLK_DOWN, "arrow_down"}, {SDLK_LEFT, "arrow_left"}, {SDLK_RIGHT, "arrow_right"},
    {SDLK_INSERT, "insert"}, {SDLK_DELETE, "delete"}, {SDLK_HOME, "home"}, {SDLK_END, "end"},
    {SDLK_PAGEUP, "page_up"}, {SDLK_PAGEDOWN, "page_down"}, {SDLK_COMMA, "comma"}, {SDLK_PERIOD, "period"},
    {SDLK_MINUS, "minus"}, {SDLK_EQUALS, "equals"}, {SDLK_SEMICOLON, "semicolon"}, {SDLK_APOSTROPHE, "apostrophe"},
    {SDLK_SLASH, "slash_forward"}, {SDLK_BACKSLASH, "slash_back"}, {SDLK_LEFTBRACKET, "bracket_open"},
    {SDLK_RIGHTBRACKET, "bracket_close"}, {SDLK_LESS, "bracket_less"}, {SDLK_GRAVE, "tilde"},
    {SDLK_KP_ENTER, "numpad_enter"}, {SDLK_KP_PLUS, "numpad_plus"}, {SDLK_KP_MINUS, "minus"},
    {SDLK_KP_MULTIPLY, "asterisk"}, {SDLK_KP_DIVIDE, "slash_forward"}, {SDLK_KP_PERIOD, "period"},
    {SDLK_NUMLOCKCLEAR, "numlock"}, {SDLK_KP_0, "0"},
};

const char *controls_key_picture(const char *name)
{
    static char text[12];
    int number = find_changeable(name);
    SDL_Scancode code = number < 0 ? 0 : functions[changeable[number].function].keys[0];
    if (is_mouse_key(code)) {
        SDL_snprintf(text, sizeof text, "mouse_%d", code - MOUSE_KEY);
        return text;
    }
    SDL_Keycode key = SDL_GetKeyFromScancode(code, SDL_KMOD_NONE, false);
    for (size_t i = 0; i < SDL_arraysize(key_pictures); i++)
        if (key == key_pictures[i].key)
            return key_pictures[i].picture;
    if ((key >= SDLK_A && key <= SDLK_Z) || (key >= SDLK_0 && key <= SDLK_9))
        SDL_snprintf(text, sizeof text, "%c", (char)key);
    else if (key >= SDLK_KP_1 && key <= SDLK_KP_9)
        SDL_snprintf(text, sizeof text, "%d", (int)(key - SDLK_KP_1) + 1);
    else if (key >= SDLK_F1 && key <= SDLK_F12)
        SDL_snprintf(text, sizeof text, "f%d", (int)(key - SDLK_F1) + 1);
    else
        return "other";
    return text;
}

const char *controls_button_name(const char *name)
{
    int number = find_changeable(name);
    return number < 0 ? "" : gamepad_input_name(functions[changeable[number].function].inputs[0]);
}

static bool share_button(int function, int other)
{
    return (function == JUMP && other == CLICK) || (function == CLICK && other == JUMP);
}

bool controls_extras_are_usual(void)
{
    for (int i = 0; i < FUNCTIONS; i++)
        if (!functions[i].controller[0] && functions[i].inputs[0])
            return false;
    return true;
}

static const char *user_of(int number, int input)
{
    for (int i = 0; i < (int)SDL_arraysize(changeable); i++)
        for (int k = 0; k < BINDINGS && i != number && changeable[i].where & changeable[number].where; k++)
            if (functions[changeable[i].function].inputs[k] == input)
                return changeable[i].name;
    return NULL;
}

static bool is_free(int number, int input)
{
    return !user_of(number, input);
}

static void give_back(void)
{
    for (int i = 0; i < (int)SDL_arraysize(changeable); i++) {
        function_t *function = &functions[changeable[i].function], usual = usual_of(changeable[i].function);
        if (!function->inputs[0] && usual.inputs[0] && is_free(i, usual.inputs[0]))
            memcpy(function->inputs, usual.inputs, sizeof usual.inputs);
    }
}

void controls_make_extras_usual(void)
{
    for (int i = 0; i < FUNCTIONS; i++)
        if (!functions[i].controller[0])
            memset(functions[i].inputs, 0, sizeof functions[i].inputs);
    give_back();
    controls_save();
}

static bool takes_needed(int input)
{
    static const int needed[] = {CLICK, CANCEL, MENU};
    for (size_t i = 0; i < SDL_arraysize(needed); i++)
        if (functions[needed[i]].inputs[0] == input)
            return true;
    return false;
}

static void part_from_click(function_t *jump)
{
    for (int k = 0; k + 1 < BINDINGS; k++)
        jump->inputs[k] = jump->inputs[k + 1];
    jump->inputs[BINDINGS - 1] = 0;
}

const char *controls_taken_by(const char *name, int input)
{
    static const char *const first[] = {"click", "cancel", "menu"};
    int number = find_changeable(name);
    for (size_t i = 0; input && i < SDL_arraysize(first); i++)
        if (functions[changeable[find_changeable(first[i])].function].inputs[0] == input)
            return first[i];
    return input && number >= 0 ? user_of(number, input) : NULL;
}

const char *controls_free_button(void)
{
    static const char *const buttons[] = {"right_shoulder", "left_stick", "left_back_1"};
    for (size_t i = 0; i < SDL_arraysize(buttons); i++)
        if (is_free(find_changeable("behind"), gamepad_input(buttons[i])))
            return buttons[i];
    return NULL;
}

void controls_change(const char *name, SDL_Scancode key, int input)
{
    int number = find_changeable(name);
    if (number < 0)
        return;
    function_t *function = &functions[changeable[number].function];
    SDL_Scancode old_key = function->keys[0];
    int old_input = function->inputs[0], changed = changeable[number].function;
    bool extra = !function->controller[0];
    if (input && extra && input != old_input && takes_needed(input)) {
        function->inputs[0] = input;
        give_back();
        controls_save();
        return;
    }
    if (input && extra && input == old_input) {
        function->inputs[0] = 0;
        give_back();
        controls_save();
        return;
    }
    function_t *jump = &functions[JUMP], *click = &functions[CLICK];
    bool shared = jump->inputs[0] && jump->inputs[0] == click->inputs[0];
    if (input && shared && changed == JUMP && input != old_input) {
        part_from_click(jump);
        old_input = jump->inputs[0];
    } else if (input && shared && changed == CLICK) {
        jump->inputs[0] = input;
    }
    for (int i = 0; i < (int)SDL_arraysize(changeable); i++) {
        function_t *other = &functions[changeable[i].function];
        if (i == number || !(changeable[i].where & changeable[number].where))
            continue;
        for (int k = 0; k < BINDINGS; k++) {
            if (key && other->keys[k] == key)
                other->keys[k] = old_key;
            if (input && other->inputs[k] == input && !share_button(changed, changeable[i].function))
                other->inputs[k] = extra ? 0 : old_input;
        }
    }
    if (key)
        function->keys[0] = key;
    if (input)
        function->inputs[0] = input;
    if (input && extra)
        give_back();
    controls_save();
}
