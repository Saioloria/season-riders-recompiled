#include "ui.h"

#include <math.h>
#include <string.h>

#include "gamepad.h"
#include "places.h"

#define TARGETS 64
#define IDS 256
#define SIDEWAYS 2.4f
#define SPEED 16.0f

typedef struct {
    int id;
    SDL_FRect area;
} target_t;

input_t input;

static target_t targets[TARGETS];
static int target_count, focus[LAYERS] = {PLACE_SIGN + 1, 0};
static layer_t layer;
static bool pointed_at, was_pointed[LAYERS], changed;
static float warmth[IDS], frame_strength;
static SDL_FRect frame;
static char picture_name[32];

void ui_begin(layer_t new_layer, float seconds)
{
    float amount = 1.0f - expf(-SPEED * seconds);
    if (layer != new_layer)
        frame_strength = 0.0f;
    layer = new_layer;
    for (int i = 0; i < IDS; i++)
        warmth[i] += ((ui_here(i) ? 1.0f : 0.0f) - warmth[i]) * amount;
    for (int i = 0; i < target_count; i++) {
        if (!ui_here(targets[i].id))
            continue;
        const SDL_FRect *goal = &targets[i].area;
        if (frame_strength < 0.05f)
            frame = *goal;
        frame.x += (goal->x - frame.x) * amount;
        frame.y += (goal->y - frame.y) * amount;
        frame.w += (goal->w - frame.w) * amount;
        frame.h += (goal->h - frame.h) * amount;
    }
    frame_strength += ((ui_here(focus[layer]) ? 1.0f : 0.0f) - frame_strength) * amount;
    target_count = 0;
    pointed_at = changed = false;
}

bool ui_over(SDL_FRect area)
{
    return SDL_PointInRectFloat(&input.pointer, &area);
}

bool ui_here(int id)
{
    return id && focus[layer] == id && (input.device != DEVICE_MOUSE || was_pointed[layer]);
}

int ui_focused(void)
{
    return ui_here(focus[layer]) ? focus[layer] : 0;
}

bool ui_target(int id, SDL_FRect area, bool pointed)
{
    if (target_count < TARGETS)
        targets[target_count++] = (target_t){id, area};
    if (pointed && input.device == DEVICE_MOUSE) {
        pointed_at = true;
        focus[layer] = id;
        if (input.clicked)
            return true;
    }
    return input.confirm && !input.woken && focus[layer] == id;
}

bool ui_button(int id, SDL_FRect area)
{
    return ui_target(id, area, ui_over(area));
}

int ui_change(int id)
{
    if (focus[layer] != id || !input.x || input.woken || input.device == DEVICE_MOUSE)
        return 0;
    changed = true;
    return input.x;
}

float ui_warmth(int id)
{
    return warmth[id];
}

void ui_focus(layer_t where, int id)
{
    focus[where] = id;
}

SDL_FRect ui_frame(float *strength)
{
    *strength = frame_strength;
    return frame;
}

static int find(int id)
{
    for (int i = 0; i < target_count; i++)
        if (targets[i].id == id)
            return i;
    return -1;
}

static float gap(float from, float from_size, float to, float to_size)
{
    return SDL_max(0.0f, SDL_max(to - (from + from_size), from - (to + to_size)));
}

static float cost(const SDL_FRect *a, const SDL_FRect *b, int x, int y)
{
    float dx = b->x + b->w / 2 - a->x - a->w / 2, dy = b->y + b->h / 2 - a->y - a->h / 2;
    float ahead = dx * (float)x + dy * (float)y;
    float aside = x ? gap(a->y, a->h, b->y, b->h) * 2.0f + SDL_fabsf(dy) * 0.35f : gap(a->x, a->w, b->x, b->w) * 2.0f + SDL_fabsf(dx) * 0.35f;
    if (ahead < 4.0f || aside > ahead * 4.0f + 60.0f)
        return -1.0f;
    return ahead + aside * SIDEWAYS;
}

static void walk(int x, int y)
{
    int from = find(focus[layer]), best = -1;
    float lowest = 0.0f;
    for (int i = 0; i < target_count && from >= 0; i++) {
        float value = i == from ? -1.0f : cost(&targets[from].area, &targets[i].area, x, y);
        if (value >= 0.0f && (best < 0 || value < lowest)) {
            best = i;
            lowest = value;
        }
    }
    if (best >= 0)
        focus[layer] = targets[best].id;
}

void ui_end(void)
{
    if (!target_count)
        return;
    if (input.device == DEVICE_MOUSE)
        was_pointed[layer] = pointed_at;
    int at = find(focus[layer]);
    if (at < 0)
        focus[layer] = targets[0].id;
    else if (input.woken)
        return;
    else if (input.turn)
        focus[layer] = targets[(at + input.turn + target_count) % target_count].id;
    else if (input.y || (input.x && !changed))
        walk(input.y ? 0 : input.x, input.y);
}

bool ui_shows_button(const char **picture)
{
    if (input.device == DEVICE_MOUSE)
        return false;
    if (input.device == DEVICE_KEYBOARD)
        SDL_strlcpy(picture_name, "key_enter", sizeof picture_name);
    else
        SDL_snprintf(picture_name, sizeof picture_name, "%s_south", gamepad_family());
    *picture = picture_name;
    return true;
}
