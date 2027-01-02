#include "interact.h"

#include <math.h>
#include <string.h>
#include <windows.h>

#include "display.h"
#include "controls.h"
#include "direct3d.h"
#include "engine.h"
#include "engine_info.h"
#include "film.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "pad_state.h"
#include "pointer.h"
#include "prompts.h"
#include "view.h"

#define THINGS 24
#define DEPTH 24
#define REACH 9.0f
#define HOLD 3
#define PATIENCE 5
#define POINTS 15
#define FAR_REACH 3.5f
#define HELPED 16
#define BESIDE 0.45f
#define PERSON_HEAD 1.55f
#define THING_ABOVE 0.15f
#define HIGH 0.5f
#define HELP_REACH 2.0f
#define HELP_PERSON 2.7f
#define HELP_HEIGHT 2.2f
#define WANTED 30
#define REACHED 200
#define PRESS_FRAMES 5
#define NEAR_SIZE 0.75f
#define ICON_SIZE 40.0f
#define SCREEN_HEIGHT 768.0f
#define MARGIN 0.02f
#define LOWEST 0.88f
#define REST_X 0.56f
#define REST_Y 0.62f
#define SADDLE "HorseSaddleItem"
#define SHOWN_IN_SADDLE 3000
#define STICK_RESTS 0.25f
#define NEAREST 0.5f
#define ASIDE 0.6f
#define THING_TAKES 0x15C
#define PERSON_FIRST 0.7f

typedef struct {
    uint32_t object;
    float distance, order;
    bool usable;
} thing_t;

typedef struct {
    float right, up;
} offset_t;

static thing_t things[THINGS];
static int thing_count, tried, point, held, misses, pressing, wanted;
static uint32_t target, saddle;
static DWORD reached;
static float aim_x, aim_y, ahead[2];
static bool competes, shows_far;
static DWORD far_seen;
static uint32_t helped[HELPED];

static uint32_t carried(void)
{
    return engine_info.carried ? MEM32(engine_info.carried) : 0;
}

static bool may_be_used(uint32_t object)
{
    if (strcmp(view_name(view_parent(object)), "Horse"))
        return true;
    return !strcmp(view_name(object), SADDLE) && !pad_state_riding();
}

static bool only_takes(uint32_t object)
{
    return view_class(object) == CLASS_THING && MEM32(object + THING_TAKES);
}

static bool ask(uint32_t object, bool *usable)
{
    float size;
    if (carried()) {
        *usable = true;
        return engine_accepts(object, carried());
    }
    if (!may_be_used(object) || only_takes(object) || (view_class(object) == CLASS_PERSON && !engine_has_words(object)) || !engine_icon(object, &size))
        return false;
    *usable = size > NEAR_SIZE;
    return true;
}

static void help_reach(uint32_t object, float x, float y, float z)
{
    float reach = view_class(object) == CLASS_PERSON ? HELP_PERSON : HELP_REACH;
    bool near_enough = !pad_state_riding() && hypotf(x, z) < reach && fabsf(y) < HELP_HEIGHT;
    int place = 0, empty = -1;
    while (place < HELPED && helped[place] != object) {
        if (!helped[place])
            empty = place;
        place++;
    }
    if (place < HELPED && !near_enough) {
        engine_set_in_reach(object, false);
        helped[place] = 0;
    } else if (place < HELPED && !engine_in_reach(object)) {
        engine_set_in_reach(object, true);
    } else if (place == HELPED && near_enough && empty >= 0 && !engine_in_reach(object) &&
               engine_set_in_reach(object, true)) {
        helped[empty] = object;
    }
}

static bool comes_first(const thing_t *a, const thing_t *b)
{
    return a->usable != b->usable ? a->usable : a->order < b->order;
}

static float order_of(uint32_t object, float distance, float x, float z)
{
    float flat = hypotf(x, z), facing = flat > NEAREST ? (x * ahead[0] + z * ahead[1]) / flat : 1.0f;
    return distance * (1.0f + ASIDE * (1.0f - facing)) * (view_class(object) == CLASS_PERSON ? PERSON_FIRST : 1.0f);
}

static void look_ahead(void)
{
    float right[3], up[3];
    direct3d_camera_axes(right, up);
    float x = right[1] * up[2] - right[2] * up[1], z = right[0] * up[1] - right[1] * up[0], length = hypotf(x, z);
    ahead[0] = length > 0.0f ? x / length : 0.0f;
    ahead[1] = length > 0.0f ? z / length : 0.0f;
}

static void add_thing(uint32_t object, const float *player)
{
    thing_t thing = {object, 0.0f, 0.0f, false};
    float place[3];
    view_place(object, place);
    float x = place[0] - player[0], y = place[1] - player[1], z = place[2] - player[2];
    thing.distance = sqrtf(x * x + y * y + z * z);
    if (thing.distance > REACH || !engine_answers(object))
        return;
    if (pad_state_riding() && !strcmp(view_name(object), SADDLE))
        saddle = object;
    thing.order = order_of(object, thing.distance, x, z);
    help_reach(object, x, y, z);
    if (!ask(object, &thing.usable))
        return;
    int position = thing_count < THINGS ? thing_count++ : THINGS - 1;
    while (position > 0 && comes_first(&thing, &things[position - 1])) {
        things[position] = things[position - 1];
        position--;
    }
    things[position] = thing;
}

static void find_things(uint32_t object, const float *player, int depth)
{
    for (uint32_t i = 0; i < view_child_count(object); i++) {
        uint32_t child = view_child(object, i);
        if (!child || !view_active(child))
            continue;
        uint32_t type = view_class(child);
        if ((type == CLASS_PERSON || type == CLASS_THING) && view_visible(child))
            add_thing(child, player);
        if (depth < DEPTH)
            find_things(child, player, depth + 1);
    }
}

static DWORD reported;

static void report(const float *player)
{
    if (!options.seconds || film_ticks() - reported < 1000)
        return;
    reported = film_ticks();
    for (int i = 0; i < min(thing_count, 8); i++) {
        float place[3];
        view_place(things[i].object, place);
        log_line("thing: %s, %.1f away, order %.1f, ahead %.2f, %s%s", view_name(things[i].object), things[i].distance, things[i].order,
                 ((place[0] - player[0]) * ahead[0] + (place[2] - player[2]) * ahead[1]) / max(things[i].distance, 0.01f), things[i].usable ? "in reach" : "too far",
                 things[i].object == target ? ", chosen" : "");
    }
}

static void refresh(void)
{
    float player[3];
    uint32_t rider = engine_find("global/Player"), root = MEM32(engine_info.engine_object);
    thing_count = 0;
    saddle = 0;
    if (!rider)
        return;
    view_place(rider, player);
    look_ahead();
    competes = engine_in_competition();
    find_things(root, player, 0);
    report(player);
}

static const thing_t *find_thing(uint32_t object)
{
    for (int i = 0; i < thing_count; i++)
        if (things[i].object == object)
            return &things[i];
    return NULL;
}

static const offset_t other[POINTS] = {{0, 0},         {0.3f, 0},      {-0.3f, 0},      {0, 0.25f}, {0, -0.25f}, {0.55f, 0.1f}, {-0.55f, 0.1f},
                                       {0.3f, -0.25f}, {-0.3f, -0.25f}, {0, HIGH}, {0, 0.8f},   {0, 1.1f},   {0, 1.4f},
                                       {0, -0.7f}, {0, -1.1f}};

static bool aim_at(const thing_t *thing, int number)
{
    static const offset_t person[] = {{0, 1.2f}, {0, 1.6f}, {0, 0.7f}, {0.2f, 1.2f}, {-0.2f, 1.2f}};
    bool is_person = view_class(thing->object) == CLASS_PERSON;
    if (number >= (int)(is_person ? ARRAYSIZE(person) : ARRAYSIZE(other)))
        return false;
    const offset_t *offset = is_person ? &person[number] : &other[number];
    float right[3], up[3], place[3], x, y;
    view_place(thing->object, place);
    direct3d_camera_axes(right, up);
    for (int i = 0; i < 3; i++)
        place[i] += right[i] * offset->right + up[i] * offset->up;
    if (!direct3d_project(place, &x, &y) || x < MARGIN || x > 1.0f - MARGIN || y < MARGIN || y > LOWEST)
        return false;
    aim_x = x;
    aim_y = y;
    return true;
}

static bool beside(uint32_t object, float *x, float *y)
{
    float right[3], up[3], place[3];
    view_place(object, place);
    direct3d_camera_axes(right, up);
    float height = view_class(object) == CLASS_PERSON ? PERSON_HEAD : THING_ABOVE;
    if (height == THING_ABOVE && object == target && other[point].up >= HIGH)
        height = other[point].up;
    for (int i = 0; i < 3; i++)
        place[i] += right[i] * BESIDE + up[i] * height;
    return direct3d_project(place, x, y) && *x > 0.0f && *x < 1.0f && *y > 0.0f && *y < 1.0f;
}

static int usable_count(void)
{
    int count = 0;
    while (count < thing_count && things[count].usable)
        count++;
    return count;
}

bool interact_looks_near(void)
{
    refresh();
    return usable_count() > 0;
}

bool interact_reaches(void)
{
    return target || pressing || film_ticks() - reached < REACHED;
}

static void rest(void)
{
    aim_x = REST_X;
    aim_y = REST_Y;
    tried = point = held = 0;
}

static void next_point(void)
{
    int count = usable_count();
    held = 0;
    for (int i = 0; i < count * POINTS; i++) {
        if (++point >= POINTS) {
            point = 0;
            tried++;
        }
        if (tried >= count)
            tried = 0;
        if (aim_at(&things[tried], point))
            return;
    }
    rest();
}

bool interact_shows_far(void)
{
    return shows_far || film_ticks() - far_seen < REACHED;
}

void interact_stop(void)
{
    shows_far = false;
    target = saddle = 0;
    thing_count = misses = pressing = wanted = 0;
    rest();
}

static void lock(uint32_t object)
{
    if (options.seconds)
        log_line("talk: %s at %.2f %.2f, %.1f away, %d in reach", view_name(object), aim_x, aim_y,
                 things[tried].distance, usable_count());
    target = object;
    misses = 0;
}

static void update(uint32_t hit)
{
    refresh();
    tried = min(tried, max(usable_count() - 1, 0));
    const thing_t *thing = target ? find_thing(target) : NULL;
    if (target) {
        misses = hit == target ? 0 : misses + 1;
        if (thing && thing->usable && misses <= PATIENCE && aim_at(thing, point))
            return;
        target = 0;
    }
    if (!usable_count()) {
        rest();
        return;
    }
    if (held > HOLD && hit == things[tried].object) {
        lock(hit);
        return;
    }
    if (options.seconds && held == HOLD && film_ticks() - reported < 400)
        log_line("aim: %s, point %d at %.2f %.2f, meets %s", view_name(things[tried].object), point, aim_x, aim_y, hit ? view_name(hit) : "nothing");
    if (held++ > HOLD || !aim_at(&things[tried], point))
        next_point();
}

static bool shows_button(uint32_t object)
{
    return strcmp(view_name(object), SADDLE) || hypotf(pad_state.move_x, pad_state.move_y) <= STICK_RESTS;
}

bool interact_may_get_off(void)
{
    return saddle && pad_state_riding() && pad_state.standing && !competes;
}

static void show_way_off(float width, float height, float size)
{
    float x, y;
    if (interact_may_get_off() && film_ticks() - pad_state.stopped < SHOWN_IN_SADDLE && beside(saddle, &x, &y))
        prompts_add(controls_input(CONTROL_CANCEL), x * width, y * height, size);
}

static void show_far(float width, float height, float size)
{
    float x, y;
    if (hypotf(pad_state.move_x, pad_state.move_y) > STICK_RESTS || (pad_state_riding() && !pad_state.standing))
        return;
    for (int i = 0; i < thing_count; i++) {
        if (things[i].usable || things[i].distance > FAR_REACH || !beside(things[i].object, &x, &y))
            continue;
        shows_far = true;
        far_seen = film_ticks();
        prompts_add_faint(controls_input(CONTROL_CLICK), x * width, y * height, size);
        break;
    }
}

bool interact_competes(void)
{
    return competes;
}

bool interact_update(bool confirm)
{
    RECT area;
    display_area(&area);
    float width = (float)area.right, height = (float)area.bottom, size = ICON_SIZE * height / SCREEN_HEIGHT;
    if (pressing) {
        refresh();
        pointer_aim(aim_x * width, aim_y * height);
        return pressing-- > 2;
    }
    shows_far = false;
    update(view_cursor_hit().object);
    if (target)
        reached = film_ticks();
    pointer_aim(aim_x * width, aim_y * height);
    wanted = confirm ? WANTED : max(wanted - 1, 0);
    show_way_off(width, height, size);
    if (!target) {
        show_far(width, height, size);
        return false;
    }
    float x, y;
    if (shows_button(target) && find_thing(target) && beside(target, &x, &y))
        prompts_add(controls_input(CONTROL_CLICK), x * width, y * height, size);
    if (wanted && !misses) {
        pressing = PRESS_FRAMES;
        wanted = 0;
    }
    return false;
}
