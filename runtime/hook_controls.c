#include <math.h>
#include <windows.h>

#include "bar.h"
#include "clip.h"
#include "display.h"
#include "engine_info.h"
#include "film.h"
#include "guest.h"
#include "view.h"
#include "watch.h"
#include "gamepad.h"
#include "hooks.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "focus.h"
#include "pad_state.h"
#include "pointer.h"
#include "rider.h"
#include "settings.h"

#define PICTURE_AREA 8
#define POINTER_FRAME 0x60
#define DESIGN_HEIGHT 768.0f
#define ENTRY_PICTURE 5
#define ACTION_SIDE 0x00
#define ACTION_FORWARD 0x01
#define ACTION_CAMERA_X 0x02
#define ACTION_CAMERA_Y 0x03
#define ACTION_MENU 0x08
#define ACTION_CAMERA_ON 0x81
#define ACTION_FASTER 0x110
#define ACTION_WHEEL_FASTER 0xA0
#define NEAR_HALT 5.0f
#define HELD 500
#define ACTION_SLOWER 0x11E
#define ACTION_SPRINT 0x129
#define ACTION_BRAKE 0x12C
#define ACTION_JUMP 0x138

#define HORSE_STEERING 0x74
#define HORSE_PAUSED 0x84
#define HORSE_HEADING 0x8C
#define HORSE_STATE 0xD8
#define HORSE_TARGET_SPEED 0xE8
#define HORSE_SPEED 0xEC
#define HORSE_FASTEST 0x19C
#define HORSE_WELLBEING 0x38C
#define HORSE_STANDS 0
#define HORSE_SLOWEST_GAIT 1
#define HORSE_SLOWEST_JUMP 3
#define HORSE_FASTEST_GAIT 5
#define HORSE_BACKWARDS 6
#define HORSE_JUMPS 7
#define SADDLE 0.15f
#define HORSE_REARS 10
#define HORSE_BRAKES_HARD 11

#define WALKER_SIDE 0xAC
#define WALKER_FORWARD 0xB0
#define WALKER_CAMERA_X 0xB4
#define WALKER_CAMERA_Y 0xB8
#define WALKER_WALK_TIME 0xC8
#define WALKER_CAMERA 0x124
#define HORSE_CAMERA 0x208
#define HORSE_CAMERA_REST 0x210

#define WALK_STICK 0.5f
#define SPRINT_STICK 0.4f
#define STEERING_RATE 5.0f
#define SPOT_RATE 1.4f
#define FOLLOW_SOON 1000
#define FOLLOW_LATER 3000
#define FOLLOW_RATE 0.5f
#define FOLLOW_FASTEST 0.35f
#define CAMERA_TILT 0.35f
#define CAMERA_ON_HORSE 0.46f
#define USUAL_RATE 60.0f
#define CAMERA_RESTED 4.0f
#define CAMERA_LATER 3.0f
#define TURN_TIME 2500
#define TURN_RATE 3.0f
#define TURNED 0.02f
#define CIRCLE 6.2831853f

static bool pointer_comes;
static uint32_t pointer_frame;
static bool in_horse_input, in_walk_input;
static uint32_t walker, ridden;
static float turning, usual_pictures = 1.0f;
static uint32_t camera_used;

static float *field(uint32_t object, uint32_t offset)
{
    return (float *)guest_pointer(object + offset);
}

static float approach(float value, float target, float step)
{
    return fabsf(target - value) <= step ? target : value + copysignf(step, target - value);
}

static float walk_scale(void)
{
    float amount = hypotf(pad_state.move_x, pad_state.move_y);
    if (!in_walk_input || settings.classic)
        return 1.0f;
    return pad_state.sprint && amount > SPRINT_STICK ? WALK_STICK / amount : WALK_STICK;
}

static float camera_value(float value, float extra)
{
    return in_horse_input ? (value * CAMERA_ON_HORSE + extra) * usual_pictures : value + extra;
}

static float stick_value(uint32_t action)
{
    switch (action) {
    case ACTION_SIDE:
        return pad_state.move_x * walk_scale();
    case ACTION_FORWARD:
        return pad_state.move_y * walk_scale();
    case ACTION_CAMERA_X:
        return camera_value(pad_state.camera_x, turning);
    case ACTION_CAMERA_Y:
        return camera_value(pad_state.camera_y * CAMERA_TILT, 0.0f);
    case ACTION_CAMERA_ON:
        return !in_horse_input && (pad_state.camera_x || pad_state.camera_y || turning) ? 1.0f : 0.0f;
    case ACTION_SPRINT:
        return in_walk_input && pad_state.sprint ? 1.0f : 0.0f;
    default:
        return 0.0f;
    }
}

static float result_of(uint32_t function, uint32_t object, int count, const uint32_t *arguments)
{
    g_ecx = object;
    native32_call_guest(function, count, arguments);
    float result = (float)X87_ST[0];
    X87_POP();
    return result;
}

static void watch(const char *who, uint32_t object, uint32_t camera)
{
    float place[3], eye[3] = {0};
    if (!options.watch[0] || !camera || !engine_info.camera_angle)
        return;
    uint32_t stack = g_esp, result = g_eax, self = g_ecx;
    float angle = result_of(engine_info.camera_angle, camera, 0, NULL);
    view_place(object, place);
    view_place(camera, eye);
    g_esp = stack;
    g_eax = result;
    g_ecx = self;
    watch_camera(who, angle, place, eye);
}

static void report_walk(void)
{
    static DWORD last;
    static float highest = -1e9f;
    float place[3];
    view_place(walker, place);
    highest = max(highest, place[1]);
    if (film_ticks() - last < 500)
        return;
    last = film_ticks();
    uint32_t camera = MEM32(walker + WALKER_CAMERA), stack = g_esp, result = g_eax;
    float angle = camera && engine_info.camera_angle ? result_of(engine_info.camera_angle, camera, 0, NULL) : 0.0f;
    g_esp = stack;
    g_eax = result;
    log_line("walk: at %.2f %.2f %.2f, highest %.2f, camera %.3f", place[0], place[1], place[2], highest, angle);
    highest = place[1];
    log_line("walk: move %.2f %.2f, sprint %d, time %.2f, follows %u, camera %.2f %.2f, controller %d",
             *field(walker, WALKER_SIDE), *field(walker, WALKER_FORWARD), pad_state.sprint,
             *field(walker, WALKER_WALK_TIME), MEM32(walker + engine_info.camera_follows), *field(walker, WALKER_CAMERA_X),
             *field(walker, WALKER_CAMERA_Y), pad_state.in_use);
}

void hook_action_value(void)
{
    uint32_t action = MEM32(g_esp + 8);
    lifted_action_value();
    pad_state.world_seen = film_ticks();
    if (!options.original) {
        if (action == ACTION_CAMERA_ON) {
            pointer_camera(X87_ST[0] != 0.0);
            if (X87_ST[0] != 0.0)
                camera_used = film_ticks();
        }
        if (pad_state.in_use && (action == ACTION_CAMERA_X || action == ACTION_CAMERA_Y))
            X87_ST[0] = 0.0;
        X87_ST[0] += stick_value(action);
    }
}

static void release_camera(uint32_t object, uint32_t action)
{
    if (!options.original && !settings.classic && walker && object == walker && action == ACTION_CAMERA_ON)
        MEM32(walker + engine_info.camera_follows) = 0;
}

static bool jump_pressed(void)
{
    return pad_state.jump == 1 && !(pad_state.clicks && focus_takes_click());
}

static bool sits_on_horse(void)
{
    float horse[3], rider[3];
    uint32_t stack = g_esp, result = g_eax, object = g_ecx;
    if (!walker)
        return true;
    view_place(ridden, horse);
    view_place(walker, rider);
    g_esp = stack;
    g_eax = result;
    g_ecx = object;
    return hypotf(horse[0] - rider[0], horse[2] - rider[2]) < SADDLE;
}

static bool too_weak_for_more(void)
{
    static const struct {
        float wellbeing, fastest;
    } limits[] = {{0.25f, 60.0f}, {0.5f, 80.0f}, {0.75f, 95.0f}};
    float speed = *field(ridden, HORSE_TARGET_SPEED), wellbeing = *field(ridden, HORSE_WELLBEING), next = fminf(speed + (fabsf(speed) < NEAR_HALT ? 10.0f : 20.0f), *field(ridden, HORSE_FASTEST));
    for (size_t i = 0; i < ARRAYSIZE(limits); i++)
        if (wellbeing < limits[i].wellbeing)
            return next > limits[i].fastest;
    return false;
}

static bool ends_backwards(void)
{
    static uint32_t pressed;
    static bool holds;
    bool backwards = *field(ridden, HORSE_TARGET_SPEED) < 0.0f;
    pressed = pad_state.slows && backwards && pressed ? pressed : film_ticks();
    holds = backwards && (holds || (pad_state.slows && film_ticks() - pressed > HELD));
    return pad_state.in_use && backwards && holds && !pad_state.slows;
}

static bool rider_presses(uint32_t action)
{
    uint32_t state = MEM32(ridden + HORSE_STATE);
    switch (action) {
    case ACTION_FASTER:
        if (settings.classic)
            return pad_state.faster != 0;
        return ends_backwards() || (pad_state.faster != 0 && (state != HORSE_BACKWARDS || *field(ridden, HORSE_TARGET_SPEED) < 0.0f));
    case ACTION_SLOWER:
        return pad_state.slower == 1 || (pad_state.slower && *field(ridden, HORSE_TARGET_SPEED) > 0.0f);
    case ACTION_JUMP:
        return state == HORSE_STANDS ? pad_state.brake == 1 && (settings.classic || sits_on_horse()) : pad_state.may_jump && jump_pressed();
    case ACTION_BRAKE:
        return pad_state.brake == 1;
    default:
        return false;
    }
}

void hook_action_pressed(void)
{
    uint32_t action = MEM32(g_esp + 8), object = g_ecx;
    bool only_jumps = in_horse_input && action == ACTION_JUMP && !options.original && !settings.classic;
    if (only_jumps && MEM32(ridden + HORSE_STATE) == HORSE_STANDS)
        MEM32(g_esp + 8) = ACTION_BRAKE;
    lifted_action_pressed();
    release_camera(object, action);
    if (options.original)
        return;
    if (only_jumps && (MEM32(ridden + HORSE_STATE) == HORSE_STANDS ? !sits_on_horse() : !pad_state.may_jump))
        g_eax = 0;
    if (in_horse_input ? rider_presses(action) : action == ACTION_JUMP && jump_pressed())
        g_eax = 1;
    if (in_horse_input && !settings.classic && (action == ACTION_FASTER || action == ACTION_WHEEL_FASTER) && too_weak_for_more())
        g_eax = 0;
    if (action == ACTION_MENU && pad_state.menu == 1)
        g_eax = 1;
}

void hook_action_released(void)
{
    uint32_t action = MEM32(g_esp + 8), object = g_ecx;
    lifted_action_released();
    release_camera(object, action);
    if (!options.original && action == ACTION_MENU && pad_state.menu == 1)
        g_eax = 1;
}

static bool is_gait(uint32_t state)
{
    return state >= HORSE_SLOWEST_GAIT && state <= HORSE_FASTEST_GAIT;
}

static void vibrate(uint32_t horse)
{
    static uint32_t last_horse, last_state;
    uint32_t state = MEM32(horse + HORSE_STATE);
    if (horse == last_horse && state != last_state && pad_state.in_use) {
        if (state == HORSE_JUMPS)
            gamepad_vibrate(0.25f, 0.5f, 160);
        else if (last_state == HORSE_JUMPS)
            gamepad_vibrate(0.8f, 0.5f, 240);
        else if (state == HORSE_REARS)
            gamepad_vibrate(0.7f, 0.5f, 450);
        else if (state == HORSE_BRAKES_HARD)
            gamepad_vibrate(1.0f, 0.7f, 550);
        else if (is_gait(state) && (is_gait(last_state) || last_state == HORSE_STANDS))
            gamepad_vibrate(0.35f, 0.6f, 180);
    }
    last_horse = horse;
    last_state = state;
}

static void report(uint32_t horse)
{
    static DWORD last;
    static float highest = -1e9f;
    float place[3];
    view_place(horse, place);
    highest = max(highest, place[1]);
    if (film_ticks() - last < 500)
        return;
    last = film_ticks();
    log_line("horse: at %.2f %.2f %.2f, highest %.2f", place[0], place[1], place[2], highest);
    highest = place[1];
    log_line("horse: state %u, paused %u, target speed %.1f of %.1f, steering %.2f, stick %.2f %.2f",
             MEM32(horse + HORSE_STATE), MEM32(horse + HORSE_PAUSED), *field(horse, HORSE_TARGET_SPEED),
             *field(horse, HORSE_FASTEST), *field(horse, HORSE_STEERING), pad_state.move_x, pad_state.move_y);
    uint32_t camera = MEM32(horse + HORSE_CAMERA), stack = g_esp, result = g_eax;
    float angle = camera && engine_info.camera_angle ? result_of(engine_info.camera_angle, camera, 0, NULL) : 0.0f, eye[3] = {0};
    g_esp = stack;
    g_eax = result;
    if (camera)
        view_place(camera, eye);
    log_line("horse: camera %.3f, height %.2f, heading %.3f", angle, eye[1] - place[1], *field(horse, HORSE_HEADING));
}

static bool wants_camera_behind(void)
{
    static bool was_down;
    bool pressed = pad_state.behind && !was_down;
    was_down = pad_state.behind != 0;
    return pressed;
}

static float angle_from_behind(uint32_t object, uint32_t camera)
{
    float facing[3] = {0};
    uint32_t stack = g_esp, result = g_eax, place = guest_push(facing, sizeof facing);
    g_ecx = object;
    native32_call_guest(engine_info.facing, 1, &place);
    for (uint32_t i = 0; i < 3; i++)
        MEMF(place + i * 4) = -MEMF(place + i * 4);
    float behind = result_of(engine_info.vector_angle, 0, 1, &place);
    float angle = result_of(engine_info.camera_angle, camera, 0, NULL);
    g_esp = stack;
    g_eax = result;
    return remainderf(angle - behind, CIRCLE);
}

static void turn_camera_behind(void)
{
    static DWORD started;
    bool moves = pad_state.move_x || pad_state.move_y || pad_state.camera_x || pad_state.camera_y;
    uint32_t camera = MEM32(walker + WALKER_CAMERA);
    turning = 0.0f;
    if (wants_camera_behind() && !moves && camera && engine_info.camera_angle)
        started = film_ticks();
    if (!started)
        return;
    float angle = camera ? angle_from_behind(walker, camera) : 0.0f;
    if (moves || fabsf(angle) < TURNED || film_ticks() - started > TURN_TIME) {
        started = 0;
        return;
    }
    turning = max(-1.0f, min(-angle * TURN_RATE, 1.0f));
}

static void note_place(uint32_t object)
{
    if (settings.hud != HUD_DETAILS || options.original)
        return;
    uint32_t kept = g_ecx;
    view_place(object, pad_state.place);
    g_ecx = kept;
    pad_state.place_seen = film_ticks();
}

void hook_walk_input(void)
{
    walker = g_ecx;
    rider_seen(walker);
    note_place(walker);
    if (options.original) {
        lifted_walk_input();
        return;
    }
    in_walk_input = true;
    lifted_walk_input();
    in_walk_input = false;
    if (!settings.classic) {
        *field(walker, WALKER_WALK_TIME) = 0.0f;
        turn_camera_behind();
    }
    watch("foot", walker, MEM32(walker + WALKER_CAMERA));
    if (options.seconds)
        report_walk();
}

void hook_pointer_shown(void)
{
    pointer_frame = g_esp;
    lifted_pointer_shown();
    bool carrying = engine_info.carried && MEM32(engine_info.carried);
    if (!options.original && (((pad_state.in_use || pad_state.by_keys) && !carrying) || pointer_gives_way()))
        g_eax = 0;
    pointer_comes = g_eax && !options.original;
}

void hook_draw_picture(void)
{
    if (pointer_comes && MEM32(g_esp + PICTURE_AREA) - pointer_frame < POINTER_FRAME) {
        RECT area;
        display_area(&area);
        float *edges = (float *)guest_pointer(MEM32(g_esp + PICTURE_AREA)), scale = max((float)area.bottom / DESIGN_HEIGHT, 0.75f);
        const float place[2] = {(float)(int)MEM32(engine_info.pointer), (float)(int)MEM32(engine_info.pointer + 4)};
        for (int i = 0; i < 4; i++)
            edges[i] = place[i % 2] + (edges[i] - place[i % 2]) * scale;
    }
    pointer_comes = false;
    lifted_draw_picture();
}

static bool hides_for_clip(uint32_t entry)
{
    return clip_runs() && MEM32(entry) == ENTRY_PICTURE;
}

void hook_draw_entry(void)
{
    if (hides_for_clip(MEM32(g_esp + 4)) || bar_replaces(MEM32(g_esp + 4)))
        g_esp += 8;
    else
        lifted_draw_entry();
}

static void hold_camera(float *rest, float seconds)
{
    static float before, held;
    static bool moved;
    if (*rest < before) {
        moved = true;
        held = 0.0f;
    }
    if (moved && settings.camera_return != RETURN_SOON && *rest < CAMERA_RESTED) {
        held += seconds;
        if (settings.camera_return == RETURN_NEVER || held < CAMERA_LATER)
            *rest = 0.0f;
    }
    if (*rest >= CAMERA_RESTED)
        moved = false;
    before = *rest;
}

static bool turns_on_the_spot(uint32_t horse)
{
    return pad_state.standing && !settings.classic && !MEM32(horse + HORSE_PAUSED) && fabsf(*field(horse, HORSE_STEERING)) > TURNED;
}

static void follow_on_the_spot(uint32_t horse)
{
    static bool follows;
    uint32_t camera = MEM32(horse + HORSE_CAMERA), wait = settings.camera_return == RETURN_LATER ? FOLLOW_LATER : FOLLOW_SOON;
    if (pad_state.camera_x || pad_state.camera_y)
        camera_used = film_ticks();
    follows |= turns_on_the_spot(horse);
    follows &= pad_state.standing && camera && engine_info.camera_angle && settings.camera_return != RETURN_NEVER && film_ticks() - camera_used > wait;
    if (!follows)
        return;
    float angle = angle_from_behind(horse, camera);
    follows = fabsf(angle) > TURNED;
    turning = max(-FOLLOW_FASTEST, min(-angle * FOLLOW_RATE, FOLLOW_FASTEST));
}

static void turn_on_the_spot(uint32_t horse, float seconds)
{
    if (turns_on_the_spot(horse))
        *field(horse, HORSE_HEADING) += *field(horse, HORSE_STEERING) * SPOT_RATE * seconds;
}

void hook_horse_input(void)
{
    static uint64_t last;
    uint32_t horse = g_ecx;
    turning = 0.0f;
    note_place(horse);
    pad_state.ridden_seen = film_ticks();
    bool stands = MEM32(horse + HORSE_STATE) == HORSE_STANDS && fabsf(*field(horse, HORSE_TARGET_SPEED)) < 1.0f;
    if (stands && !pad_state.standing)
        pad_state.stopped = film_ticks();
    pad_state.standing = stands;
    uint32_t state = MEM32(horse + HORSE_STATE);
    pad_state.jumping = state == HORSE_JUMPS;
    pad_state.may_jump = state >= HORSE_SLOWEST_JUMP && state <= HORSE_FASTEST_GAIT;
    if (options.original) {
        lifted_horse_input();
        return;
    }
    uint64_t now = film_nanoseconds();
    float seconds = (float)min((double)(now - last) / 1e9, 0.1);
    last = now;
    usual_pictures = seconds * USUAL_RATE;
    float steering = *field(horse, HORSE_STEERING);
    ridden = horse;
    follow_on_the_spot(horse);
    g_ecx = horse;
    in_horse_input = true;
    lifted_horse_input();
    in_horse_input = false;
    if (pad_state.move_x != 0.0f)
        *field(horse, HORSE_STEERING) = approach(steering, pad_state.move_x, STEERING_RATE * seconds);
    turn_on_the_spot(horse, seconds);
    if (pad_state.camera_x != 0.0f || pad_state.camera_y != 0.0f)
        *field(horse, HORSE_CAMERA_REST) = 0.0f;
    else if (wants_camera_behind())
        *field(horse, HORSE_CAMERA_REST) = CAMERA_RESTED;
    hold_camera(field(horse, HORSE_CAMERA_REST), seconds);
    vibrate(horse);
    watch_horse(MEM32(horse + HORSE_STATE), *field(horse, HORSE_TARGET_SPEED), *field(horse, HORSE_SPEED), *field(horse, HORSE_WELLBEING));
    watch("horse", horse, MEM32(horse + HORSE_CAMERA));
    if (options.seconds)
        report(horse);
}
