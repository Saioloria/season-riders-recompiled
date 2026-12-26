#include "interact.h"

#include <string.h>
#include <windows.h>

#include "controls.h"
#include "log.h"
#include "options.h"
#include "pad_state.h"
#include "pointer.h"
#include "prompts.h"
#include "view.h"

#define COLUMNS 9
#define ROWS 6
#define LEFT 0.18f
#define TOP 0.24f
#define STEP_X 0.08f
#define STEP_Y 0.09f
#define SADDLE "HorseSaddleItem"
#define SADDLE_COLUMNS 7
#define SADDLE_ROWS 5
#define SADDLE_LEFT 0.46f
#define SADDLE_TOP 0.44f
#define SADDLE_STEP 0.02f
#define NEARBY 24
#define NEARBY_STEP 0.022f
#define HISTORY 4
#define HOLD 3
#define PATIENCE 4
#define LOST 40
#define WANTED 30
#define ICON_SIZE 40.0f
#define SCREEN_HEIGHT 768.0f
#define PRESS_FRAMES 5
#define NEAR_SIZE 0.75f

typedef struct {
    float x, y;
} place_t;

typedef enum { SEARCH, VERIFY, LOCKED } stage_t;

static stage_t stage;
static place_t aim, found, history[HISTORY];
static int sample, nearby = NEARBY, candidate, held, misses, pressing, wanted, lost = LOST;
static uint32_t target;
static bool saddle_turn;

static bool belongs_to_horse(uint32_t object)
{
    return !strcmp(view_name(view_parent(object)), "Horse");
}

static bool is_saddle(uint32_t object)
{
    return !strcmp(view_name(object), SADDLE);
}

static bool is_hit(const cursor_hit_t *hit)
{
    return hit->object && hit->icon && hit->size > NEAR_SIZE;
}

static bool may_use(const cursor_hit_t *hit)
{
    if (!is_hit(hit))
        return false;
    if (!belongs_to_horse(hit->object))
        return true;
    return is_saddle(hit->object) && (!pad_state_riding() || pad_state.standing);
}

static place_t saddle_place(void)
{
    static int number;
    number = (number + 1) % (SADDLE_COLUMNS * SADDLE_ROWS);
    return (place_t){SADDLE_LEFT + (float)(number % SADDLE_COLUMNS) * SADDLE_STEP,
                     SADDLE_TOP + (float)(number / SADDLE_COLUMNS) * SADDLE_STEP};
}

static place_t grid_place(void)
{
    static const signed char columns[COLUMNS] = {0, -1, 1, -2, 2, -3, 3, -4, 4};
    static const signed char rows[ROWS] = {2, 3, 1, 4, 0, 5};
    sample = (sample + 1) % (COLUMNS * ROWS);
    return (place_t){LEFT + (float)(columns[sample / ROWS] + COLUMNS / 2) * STEP_X,
                     TOP + (float)rows[sample % ROWS] * STEP_Y};
}

static place_t nearby_place(void)
{
    static const signed char around[NEARBY][2] = {
        {0, -1}, {0, 1}, {-1, 0}, {1, 0}, {-1, -1}, {1, -1}, {-1, 1}, {1, 1}, {0, -2}, {0, 2}, {-2, 0}, {2, 0},
        {-2, -1}, {2, -1}, {-2, 1}, {2, 1}, {-1, -2}, {1, -2}, {-1, 2}, {1, 2}, {0, -3}, {0, 3}, {-3, 0}, {3, 0},
    };
    const signed char *offset = around[nearby++];
    return (place_t){found.x + (float)offset[0] * NEARBY_STEP, found.y + (float)offset[1] * NEARBY_STEP};
}

static void aim_at(place_t place)
{
    for (int i = HISTORY - 1; i > 0; i--)
        history[i] = history[i - 1];
    history[0] = aim = place;
}

static void search(void)
{
    saddle_turn = !saddle_turn && pad_state_riding() && pad_state.standing;
    stage = SEARCH;
    if (nearby < NEARBY)
        aim_at(nearby_place());
    else
        aim_at(saddle_turn ? saddle_place() : grid_place());
}

static void look_around(place_t place)
{
    found = place;
    nearby = 0;
}

void interact_stop(void)
{
    stage = SEARCH;
    target = 0;
    misses = pressing = wanted = 0;
    lost = LOST;
    nearby = NEARBY;
    sample = -1;
}

static void lock(const cursor_hit_t *hit)
{
    if (options.seconds && target != hit->object)
        log_line("talk: %s, class %02X, icon %d size %.2f at %.2f %.2f", view_name(hit->object),
                 view_class(hit->object), hit->icon, hit->size, aim.x, aim.y);
    stage = LOCKED;
    target = hit->object;
    found = aim;
    misses = lost = 0;
}

static void verify(const cursor_hit_t *hit)
{
    if (++held <= HOLD)
        return;
    if (may_use(hit)) {
        lock(hit);
        return;
    }
    held = 0;
    if (++candidate < HISTORY)
        aim = history[candidate];
    else
        search();
}

static void update(const cursor_hit_t *hit)
{
    switch (stage) {
    case SEARCH:
        if (may_use(hit)) {
            stage = VERIFY;
            candidate = held = 0;
            break;
        }
        if (is_hit(hit) && nearby == NEARBY && !pad_state_riding())
            look_around(history[1]);
        search();
        break;
    case VERIFY:
        verify(hit);
        break;
    case LOCKED:
        if (may_use(hit)) {
            misses = 0;
            target = hit->object;
        } else if (++misses > PATIENCE) {
            look_around(aim);
            search();
        }
        break;
    }
}

bool interact_update(bool confirm)
{
    RECT area;
    cursor_hit_t hit = view_cursor_hit();
    GetClientRect(pointer_window(), &area);
    float width = (float)area.right, height = (float)area.bottom;
    if (pressing) {
        pointer_aim(found.x * width, found.y * height);
        return pressing-- > 2;
    }
    update(&hit);
    pointer_aim(aim.x * width, aim.y * height);
    if (stage != LOCKED && lost < LOST)
        lost++;
    if (confirm)
        wanted = WANTED;
    else if (wanted)
        wanted--;
    if (lost == LOST) {
        target = 0;
        return false;
    }
    prompts_add(controls_input(CONTROL_CLICK), found.x * width, found.y * height, ICON_SIZE * height / SCREEN_HEIGHT);
    if (wanted && stage == LOCKED && !misses) {
        pressing = PRESS_FRAMES;
        wanted = 0;
    }
    return false;
}
