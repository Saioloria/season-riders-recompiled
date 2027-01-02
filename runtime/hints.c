#include "hints.h"

#include <SDL3/SDL.h>
#include <math.h>

#include "caption.h"
#include "controls.h"
#include "engine.h"
#include "engine_info.h"
#include "film.h"
#include "gamepad.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "pages.h"
#include "pad_state.h"
#include "prompts.h"
#include "settings.h"
#include "spacing.h"
#include "words.h"

#define PARTS 4
#define HEIGHT 0.062f
#define PICTURE 1.15f
#define AT 0.79f
#define AT_ABOVE 0.705f
#define AT_BELOW 0.79f
#define PUSHED 0.5f
#define LONGEST_STEP 100
#define SHOWN_FOR 9000
#define BETWEEN 6000
#define PUSHING 500
#define OFFERED_AFTER 3
#define OFFERED_AGAIN 300000

typedef enum { HINT_GAITS, HINT_SPRINT, HINT_BEHIND, HINT_MAP, HINTS } hint_t;

static const Uint32 patience[HINTS] = {1200, 3500, 4000, 45000};
static Uint32 waited[HINTS], shown_for, resting, pushing;
static int shown = -1, came;
static bool offers;
static Uint64 offered;

static void draw_at(const hint_part_t *parts, int count, float width, float height, float at)
{
    float size = height * HEIGHT, picture = size * PICTURE, before[PARTS], wide[PARTS], total = 0.0f;
    for (int i = 0; i < count; i++) {
        prompt_edges_t edges = prompts_edges(parts[i].input, picture);
        before[i] = edges.left + edges.right + edges.tall * GAP_INSIDE;
        wide[i] = caption_width(parts[i].text, size);
        total += before[i] + wide[i] + (i ? size : 0.0f);
    }
    float left = (width - total) / 2.0f;
    for (int i = 0; i < count; i++) {
        prompts_add_from(parts[i].input, left, height * at, picture);
        prompts_add_caption(parts[i].text, left + before[i] + wide[i] / 2.0f, height * at, wide[i], size, true);
        left += before[i] + wide[i] + size;
    }
}

void hints_draw(const hint_part_t *parts, int count, float width, float height)
{
    draw_at(parts, count, width, height, AT);
}

static bool is_known(hint_t hint)
{
    return !settings.show_hints || settings.hints >> hint & 1;
}

static void learn(hint_t hint)
{
    if (is_known(hint))
        return;
    settings.hints |= 1 << hint;
    controls_save();
    if (options.seconds)
        log_line("hint: %d is known", (int)hint);
}

static bool is_done(hint_t hint)
{
    switch (hint) {
    case HINT_GAITS: return pad_state.faster != 0;
    case HINT_SPRINT: return pad_state.sprint && !pad_state_riding();
    case HINT_BEHIND: return pad_state.behind != 0;
    default: return pages_show_map();
    }
}

static bool fits(hint_t hint)
{
    bool rides = pad_state_riding();
    switch (hint) {
    case HINT_GAITS: return rides && pad_state.standing;
    case HINT_SPRINT: return !rides && hypotf(pad_state.move_x, pad_state.move_y) > PUSHED;
    case HINT_BEHIND: return hypotf(pad_state.camera_x, pad_state.camera_y) > 0.0f;
    default: return true;
    }
}

static void draw(hint_t hint, float width, float height)
{
    const hint_part_t gaits[] = {{controls_input(CONTROL_FASTER), word(WORD_FASTER)}, {controls_input(CONTROL_SLOWER), word(WORD_SLOWER)}};
    const hint_part_t single[HINTS] = {
        [HINT_SPRINT] = {controls_input(CONTROL_SPRINT), word(WORD_SPRINT)},
        [HINT_BEHIND] = {controls_input(CONTROL_BEHIND), word(WORD_BEHIND)},
        [HINT_MAP] = {controls_input(CONTROL_MAP), word_of_game("MAP", "Map")},
    };
    float at = offers ? AT_ABOVE : AT;
    if (hint == HINT_GAITS)
        draw_at(gaits, 2, width, height, at);
    else
        draw_at(&single[hint], 1, width, height, at);
}

static void count_hint(void)
{
    Uint64 now = film_ticks();
    came++;
    offers = came >= OFFERED_AFTER && (!offered || now - offered > OFFERED_AGAIN) && controls_free_button();
    offered = offers ? now : offered;
}

static bool switched_off(float width, float height)
{
    static bool was_down;
    char text[64];
    const char *button = controls_free_button();
    bool down = button && gamepad_pressed(gamepad_input(button)), pressed = down && !was_down;
    was_down = down;
    if (!button || !offers)
        return false;
    SDL_snprintf(text, sizeof text, "%s: %s", word(WORD_HINTS), word(WORD_OFF));
    const hint_part_t part = {button, text};
    draw_at(&part, 1, width, height, AT_BELOW);
    if (!pressed)
        return false;
    settings.show_hints = false;
    controls_save();
    return true;
}

static void show_carried(float width, float height)
{
    const hint_part_t bag = {controls_input(CONTROL_WINDOWS), word_of_game("INVENTORY", "Inventory")};
    hints_draw(&bag, 1, width, height);
}

static int next_hint(Uint32 passed)
{
    int next = -1;
    for (int i = HINTS - 1; i >= 0; i--) {
        waited[i] = fits((hint_t)i) ? waited[i] + passed : i == HINT_GAITS ? 0 : waited[i];
        if (!is_known((hint_t)i) && waited[i] >= patience[i])
            next = i;
    }
    pushing = fits(HINT_GAITS) && pad_state.move_y > PUSHED ? pushing + passed : 0;
    return pushing >= PUSHING && !is_known(HINT_GAITS) ? HINT_GAITS : next;
}

void hints_show(float width, float height, bool possible)
{
    static Uint64 last;
    Uint64 now = film_ticks();
    Uint32 passed = (Uint32)SDL_min(now - last, LONGEST_STEP);
    last = now;
    for (int i = 0; i < HINTS; i++) {
        if (!is_done((hint_t)i) || (!possible && i != HINT_MAP))
            continue;
        learn((hint_t)i);
        if (shown == i)
            shown = -1;
    }
    if (!possible)
        return;
    if (engine_info.carried && MEM32(engine_info.carried)) {
        show_carried(width, height);
        return;
    }
    int next = next_hint(passed);
    resting -= SDL_min(resting, passed);
    if (shown < 0 && next >= 0 && (!resting || next == HINT_GAITS)) {
        shown = next;
        shown_for = 0;
        count_hint();
        if (options.seconds)
            log_line("hint: %d is shown", shown);
    }
    if (shown < 0)
        return;
    shown_for += passed;
    bool left = shown == HINT_GAITS && !fits(HINT_GAITS);
    if (!left && shown_for <= SHOWN_FOR) {
        draw((hint_t)shown, width, height);
        if (switched_off(width, height))
            shown = -1;
        return;
    }
    if (!left)
        learn((hint_t)shown);
    shown = -1;
    resting = BETWEEN;
}
