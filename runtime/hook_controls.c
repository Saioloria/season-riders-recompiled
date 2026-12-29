#include <math.h>
#include <windows.h>

#include "bar.h"
#include "display.h"
#include "engine_info.h"
#include "film.h"
#include "guest.h"
#include "view.h"
#include "gamepad.h"
#include "hooks.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "pad_state.h"
#include "pointer.h"
#include "settings.h"

#define PICTURE_AREA 8
#define POINTER_FRAME 0x60
#define DESIGN_HEIGHT 768.0f
#define ACTION_SIDE 0x00
#define ACTION_FORWARD 0x01
#define ACTION_CAMERA_X 0x02
#define ACTION_CAMERA_Y 0x03
#define ACTION_MENU 0x08
#define ACTION_CAMERA_ON 0x81
#define ACTION_SPRINT 0x129
#define ACTION_BRAKE 0x12C
#define ACTION_JUMP 0x138

#define HORSE_STEERING 0x74
#define HORSE_PAUSED 0x84
#define HORSE_STATE 0xD8
#define HORSE_TARGET_SPEED 0xE8
#define HORSE_SLOWEST 0x198
#define HORSE_FASTEST 0x19C
#define HORSE_STANDS 0
#define HORSE_SLOWEST_GAIT 1
#define HORSE_FASTEST_GAIT 5
#define HORSE_REVERSES 6
#define HORSE_JUMPS 7
#define HORSE_BRAKES 10
#define HORSE_BRAKES_HARD 11

#define WALKER_SIDE 0xAC
#define WALKER_FORWARD 0xB0
#define WALKER_CAMERA_X 0xB4
#define WALKER_CAMERA_Y 0xB8
#define WALKER_WALK_TIME 0xC8
#define WALKER_CAMERA 0x124
#define HORSE_CAMERA_REST 0x210

#define WALK_STICK 0.5f
#define SPRINT_STICK 0.4f
#define REVERSE_SPEED 20.0f
#define STEERING_RATE 5.0f
#define SPEED_RATE 70.0f
#define CAMERA_TILT 0.35f
#define CAMERA_RESTED 4.0f
#define CAMERA_LATER 3.0f
#define TURN_TIME 2500
#define TURN_RATE 3.0f
#define TURNED 0.02f
#define CIRCLE 6.2831853f

static uint32_t pointer_frame;
static bool pointer_comes;
static bool in_horse_input, in_walk_input;
static uint32_t walker;
static float turning;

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

static float stick_value(uint32_t action)
{
    switch (action) {
    case ACTION_SIDE:
        return pad_state.move_x * walk_scale();
    case ACTION_FORWARD:
        return pad_state.move_y * walk_scale();
    case ACTION_CAMERA_X:
        return pad_state.camera_x + turning;
    case ACTION_CAMERA_Y:
        return pad_state.camera_y * CAMERA_TILT;
    case ACTION_CAMERA_ON:
        return !in_horse_input && (pad_state.camera_x || pad_state.camera_y || turning) ? 1.0f : 0.0f;
    case ACTION_SPRINT:
        return in_walk_input && pad_state.sprint ? 1.0f : 0.0f;
    default:
        return 0.0f;
    }
}

static void report_walk(void)
{
    static DWORD last;
    if (GetTickCount() - last < 500)
        return;
    last = GetTickCount();
    log_line("walk: move %.2f %.2f, sprint %d, time %.2f, follows %u, camera %.2f %.2f, controller %d",
             *field(walker, WALKER_SIDE), *field(walker, WALKER_FORWARD), pad_state.sprint,
             *field(walker, WALKER_WALK_TIME), MEM32(walker + engine_info.camera_follows), *field(walker, WALKER_CAMERA_X),
             *field(walker, WALKER_CAMERA_Y), pad_state.in_use);
}

void hook_action_value(void)
{
    uint32_t action = MEM32(g_esp + 8);
    lifted_action_value();
    pad_state.world_seen = GetTickCount();
    if (!options.original) {
        if (action == ACTION_CAMERA_ON)
            pointer_camera(X87_ST[0] != 0.0);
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

void hook_action_pressed(void)
{
    uint32_t action = MEM32(g_esp + 8), object = g_ecx;
    lifted_action_pressed();
    release_camera(object, action);
    if (options.original)
        return;
    if ((action == ACTION_JUMP && pad_state.jump == 1) || (action == ACTION_BRAKE && pad_state.brake == 1) ||
        (action == ACTION_MENU && pad_state.menu == 1))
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

static bool may_change_speed(uint32_t horse)
{
    if (MEM32(horse + HORSE_PAUSED) || !engine_info.horse_obeys)
        return false;
    g_ecx = horse;
    native32_call_guest(engine_info.horse_obeys, 0, NULL);
    return g_eax != 0;
}

static float wanted_speed(uint32_t horse, float speed)
{
    uint32_t state = MEM32(horse + HORSE_STATE);
    if (pad_state.move_y > 0.0f)
        return pad_state.move_y * *field(horse, HORSE_FASTEST);
    if (pad_state.move_y < -0.5f && speed <= 0.0f && (state == HORSE_STANDS || state == HORSE_REVERSES))
        return pad_state.move_y * REVERSE_SPEED;
    return 0.0f;
}

static bool is_gait(uint32_t state)
{
    return state >= HORSE_SLOWEST_GAIT && state <= HORSE_FASTEST_GAIT;
}

static void vibrate(uint32_t horse)
{
    static uint32_t last_horse, last_state;
    uint32_t state = MEM32(horse + HORSE_STATE);
    if (horse == last_horse && state != last_state) {
        if (state == HORSE_JUMPS)
            gamepad_vibrate(0.15f, 0.35f, 120);
        else if (last_state == HORSE_JUMPS)
            gamepad_vibrate(0.7f, 0.4f, 200);
        else if (state == HORSE_BRAKES || state == HORSE_BRAKES_HARD)
            gamepad_vibrate(0.35f, 0.2f, 250);
        else if (is_gait(state) && is_gait(last_state))
            gamepad_vibrate(0.0f, 0.3f, 70);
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
    if (GetTickCount() - last < 500)
        return;
    last = GetTickCount();
    log_line("horse: at %.2f %.2f %.2f, highest %.2f", place[0], place[1], place[2], highest);
    highest = place[1];
    log_line("horse: state %u, paused %u, target speed %.1f of %.1f, steering %.2f, stick %.2f %.2f",
             MEM32(horse + HORSE_STATE), MEM32(horse + HORSE_PAUSED), *field(horse, HORSE_TARGET_SPEED),
             *field(horse, HORSE_FASTEST), *field(horse, HORSE_STEERING), pad_state.move_x, pad_state.move_y);
}

static bool wants_camera_behind(void)
{
    static bool was_down;
    bool pressed = pad_state.behind && !was_down;
    was_down = pad_state.behind != 0;
    return pressed;
}

static float result_of(uint32_t function, uint32_t object, int count, const uint32_t *arguments)
{
    g_ecx = object;
    native32_call_guest(function, count, arguments);
    float result = (float)X87_ST[0];
    X87_POP();
    return result;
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
    pad_state.place_seen = GetTickCount();
}

void hook_walk_input(void)
{
    walker = g_ecx;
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
    if (options.seconds)
        report_walk();
}

void hook_pointer_shown(void)
{
    pointer_frame = g_esp;
    lifted_pointer_shown();
    bool carrying = engine_info.carried && MEM32(engine_info.carried);
    if (!options.original && pad_state.in_use && !carrying)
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

void hook_draw_entry(void)
{
    if (bar_replaces(MEM32(g_esp + 4)))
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

void hook_horse_input(void)
{
    static bool riding_by_stick;
    static float ride_speed;
    static uint64_t last;
    uint32_t horse = g_ecx;
    turning = 0.0f;
    note_place(horse);
    pad_state.ridden_seen = GetTickCount();
    pad_state.standing = MEM32(horse + HORSE_STATE) == HORSE_STANDS && fabsf(*field(horse, HORSE_TARGET_SPEED)) < 1.0f;
    pad_state.jumping = MEM32(horse + HORSE_STATE) == HORSE_JUMPS;
    if (options.original) {
        lifted_horse_input();
        return;
    }
    uint64_t now = film_nanoseconds();
    float seconds = (float)min((double)(now - last) / 1e9, 0.1);
    last = now;
    float steering = *field(horse, HORSE_STEERING);
    if (pad_state.move_y != 0.0f && !riding_by_stick) {
        riding_by_stick = true;
        ride_speed = *field(horse, HORSE_TARGET_SPEED);
    }
    if (pad_state.brake)
        ride_speed = 0.0f;
    bool obeys = riding_by_stick && !pad_state.brake && may_change_speed(horse);
    if (obeys)
        ride_speed = approach(ride_speed, wanted_speed(horse, ride_speed), SPEED_RATE * seconds);
    g_ecx = horse;
    in_horse_input = true;
    lifted_horse_input();
    in_horse_input = false;
    if (obeys) {
        ride_speed = max(*field(horse, HORSE_SLOWEST), min(ride_speed, *field(horse, HORSE_FASTEST)));
        *field(horse, HORSE_TARGET_SPEED) = ride_speed;
        if (pad_state.move_y == 0.0f && ride_speed == 0.0f)
            riding_by_stick = false;
    }
    if (pad_state.move_x != 0.0f)
        *field(horse, HORSE_STEERING) = approach(steering, pad_state.move_x, STEERING_RATE * seconds);
    if (pad_state.camera_x != 0.0f || pad_state.camera_y != 0.0f)
        *field(horse, HORSE_CAMERA_REST) = 0.0f;
    else if (wants_camera_behind())
        *field(horse, HORSE_CAMERA_REST) = CAMERA_RESTED;
    hold_camera(field(horse, HORSE_CAMERA_REST), seconds);
    vibrate(horse);
    if (options.seconds)
        report(horse);
}
