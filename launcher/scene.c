#include "scene.h"

#include <math.h>
#include <string.h>

#include "draw.h"
#include "flight.h"
#include "gl.h"
#include "log.h"
#include "pictures.h"

#define SEASONS 4
#define PATH 15
#define STRIDE 11
#define FRAMES_A_SECOND 22.0f
#define FADE_FROM 3.45f
#define FADE 0.7f
#define WIPE 1.15f
#define PAUSE 5.0f

typedef struct {
    float season[4], air[3], sun[3], sky[3], beam[3], jacket[3], flakes[3];
    float place[3];
    float path[PATH], rider_width, rider_depth, rider_seconds;
    int flake_count;
} season_t;

static const season_t seasons[SEASONS] = {
    {{0.0011f, 13, 0.62f, 0}, {0.42f, 0.36f, 0.42f}, {1, 0.52f, 0.25f}, {1.0f, 0.74f, 0.52f}, {1.5f, 0.86f, 0.42f},
     {0.30f, 0.035f, 0.02f}, {1, 0.80f, 0.56f}, {0.500f, 0.180f, 0.445f},
     {0.7287f, 0.7181f, 0.7131f, 0.7089f, 0.7246f, 0.7222f, 0.7127f, 0.7125f, 0.7062f, 0.6983f, 0.7111f, 0.7138f, 0.7241f, 0.7337f, 0.7333f},
     0.100f, 36, 9, 64},
    {{0.0009f, -17, 0.70f, 1}, {0.32f, 0.40f, 0.68f}, {1, 0.55f, 0.52f}, {0.55f, 0.70f, 1.05f}, {0.95f, 0.68f, 0.76f},
     {0.045f, 0.10f, 0.30f}, {0.86f, 0.92f, 1}, {0.438f, 0.190f, 0.440f},
     {0.7401f, 0.7402f, 0.7402f, 0.7530f, 0.7577f, 0.7615f, 0.7570f, 0.7443f, 0.7392f, 0.7360f, 0.7455f, 0.7559f, 0.7671f, 0.7702f, 0.7667f},
     0.100f, 36, 10, 260},
    {{0.0013f, -20, 0.66f, 2}, {0.62f, 0.72f, 0.78f}, {1, 0.86f, 0.66f}, {0.82f, 0.95f, 1.0f}, {1.35f, 1.10f, 0.80f},
     {0.50f, 0.16f, 0.22f}, {1, 0.97f, 0.92f}, {0.386f, 0.185f, 0.440f},
     {0.7353f, 0.7436f, 0.7528f, 0.7611f, 0.7712f, 0.7725f, 0.7687f, 0.7600f, 0.7422f, 0.7415f, 0.7414f, 0.7355f, 0.7239f, 0.7371f, 0.7381f},
     0.095f, 38, 9, 60},
    {{0.0006f, 12, 0.90f, 3}, {0.62f, 0.34f, 0.30f}, {1, 0.42f, 0.18f}, {1.0f, 0.62f, 0.44f}, {1.7f, 0.70f, 0.32f},
     {0.78f, 0.64f, 0.36f}, {1, 0.70f, 0.42f}, {0.450f, 0.185f, 0.440f},
     {0.7298f, 0.7278f, 0.7321f, 0.7401f, 0.7378f, 0.7390f, 0.7412f, 0.7334f, 0.7200f, 0.7156f, 0.7092f, 0.7152f, 0.7155f, 0.7059f, 0.7087f},
     0.088f, 42, 10, 46},
};
static texture_t room[6], medal[4], mask, sash[2], vista[SEASONS], depth[SEASONS], rider[2];
static target_t view, stage_picture, flight_picture, soft[2], softer[2];
static GLuint room_program, vista_program, sash_program, flake_program, blur_program, finish_program, flight_program, flake_array;
static SDL_Surface *mask_pixels;

static scene_wish_t wish;
static float hot[PLACES + 1], ready[4], lamp, outside, away, focus[2] = {0.2f, 0.4f}, strength, ride, clock_time, flight = -1.0f,
             arrival = 1.0f, wipe;
static int from_season, to_season;
static bool started;

static float clamped(float value)
{
    return SDL_clamp(value, 0.0f, 1.0f);
}

static float eased(float value)
{
    value = clamped(value);
    return value * value * (3.0f - 2.0f * value);
}

static float nearer(float now, float goal, float speed, float seconds)
{
    return goal + (now - goal) * expf(-speed * seconds);
}

static float mixed(float a, float b, float amount)
{
    return a + (b - a) * amount;
}

bool scene_start(void)
{
    picture_t pictures[] = {
        {"room-sky.jpg", &room[0], false, NULL},      {"room-sun.jpg", &room[1], false, NULL},
        {"room-lamp.jpg", &room[2], true, NULL},      {"room-fill.jpg", &room[3], false, NULL},
        {"room-normal.jpg", &room[4], false, NULL},   {"room-color.jpg", &room[5], false, NULL},
        {"medal-sky.jpg", &medal[0], true, NULL},     {"medal-sun.jpg", &medal[1], true, NULL},
        {"medal-lamp.jpg", &medal[2], true, NULL},    {"medal-fill.jpg", &medal[3], true, NULL},
        {"room-mask.png", NULL, false, NULL},         {"sash-in.png", &sash[0], true, NULL},
        {"sash-out.jpg", &sash[1], true, NULL},       {"rider-color.png", &rider[0], true, NULL},
        {"rider-shape.jpg", &rider[1], true, NULL},   {"vista-autumn.jpg", &vista[0], true, NULL},
        {"vista-winter.jpg", &vista[1], true, NULL},  {"vista-spring.jpg", &vista[2], true, NULL},
        {"vista-summer.jpg", &vista[3], true, NULL},  {"depth-autumn.png", &depth[0], false, NULL},
        {"depth-winter.png", &depth[1], false, NULL}, {"depth-spring.png", &depth[2], false, NULL},
        {"depth-summer.png", &depth[3], false, NULL},
    };
    Uint64 since = SDL_GetTicks();
    if (!pictures_load(pictures, SDL_arraysize(pictures)))
        return false;
    mask_pixels = pictures[10].surface;
    gl_upload(&mask, mask_pixels, false);
    room_program = gl_program("screen.vert", "room.frag");
    vista_program = gl_program("screen.vert", "vista.frag");
    sash_program = gl_program("sash.vert", "sash.frag");
    flake_program = gl_program("flake.vert", "flake.frag");
    blur_program = gl_program("screen.vert", "blur.frag");
    finish_program = gl_program("screen.vert", "finish.frag");
    flight_program = gl_program("screen.vert", "flight.frag");
    gl.GenVertexArrays(1, &flake_array);
    log_line("pictures ready after %u ms", (unsigned)(SDL_GetTicks() - since));
    return room_program && vista_program && sash_program && flake_program && blur_program && finish_program && flight_program;
}

int scene_place_at(float x, float y)
{
    if (!mask_pixels || x < 0 || y < 0 || x >= STAGE_WIDTH || y >= STAGE_HEIGHT)
        return -1;
    const Uint8 *pixel = (const Uint8 *)mask_pixels->pixels +
                         (int)(y / STAGE_HEIGHT * (float)mask_pixels->h) * mask_pixels->pitch +
                         (int)(x / STAGE_WIDTH * (float)mask_pixels->w) * 4;
    if (pixel[1] > 255 * 0.34f)
        return pixel[0] / 16 - 1;
    const SDL_FPoint point = {x, y};
    for (int i = 0; i < PLACES; i++)
        if (SDL_PointInRectFloat(&point, &places[i].plate))
            return i;
    return SDL_PointInRectFloat(&point, &places[PLACE_CONTROLS].thing) ? PLACE_CONTROLS : -1;
}

void scene_leave(void)
{
    if (flight < 0.0f) {
        flight = 0.0f;
        if (!wish.calm)
            flight_begin();
        else
            flight = FADE_FROM;
    }
}

void scene_come_back(void)
{
    flight_end();
    flight = -1.0f;
    arrival = 0.0f;
    ride = -PAUSE;
}

float scene_left(void)
{
    return flight;
}

void scene_skip(float seconds)
{
    flight = SDL_max(flight, seconds);
}

static void update_season(float seconds)
{
    if (wish.chosen != to_season) {
        if (wipe > 0.5f)
            from_season = to_season;
        to_season = wish.chosen;
        wipe = 0.0001f;
        ride = 0.0f;
    }
    if (wipe > 0.0f) {
        wipe += seconds / (wish.calm ? 0.01f : WIPE);
        if (wipe >= 1.0f) {
            from_season = to_season;
            wipe = 0.0f;
        }
    }
}

static void update_focus(float seconds)
{
    float speed = wish.calm ? 60.0f : 11.0f;
    for (int i = 0; i < PLACES; i++)
        hot[i + 1] = nearer(hot[i + 1], i == wish.hot ? 1.0f : 0.0f, speed, seconds);
    if (wish.hot >= 0) {
        const SDL_FRect *thing = &places[wish.hot].thing;
        float x = (thing->x + thing->w / 2) / STAGE_WIDTH, y = (thing->y + thing->h * 0.42f) / STAGE_HEIGHT;
        if (strength < 0.03f) {
            focus[0] = x;
            focus[1] = y;
        }
        focus[0] = nearer(focus[0], x, speed * 0.8f, seconds);
        focus[1] = nearer(focus[1], y, speed * 0.8f, seconds);
    }
    strength = nearer(strength, wish.hot >= 0 ? 1.0f : 0.0f, speed * 0.7f, seconds);
}

void scene_update(const scene_wish_t *new_wish, float seconds)
{
    float speed = new_wish->calm ? 60.0f : 1.0f;
    wish = *new_wish;
    if (!started) {
        started = true;
        from_season = to_season = wish.chosen;
        memcpy(ready, wish.ready, sizeof ready);
        lamp = 1.0f;
        outside = wish.open ? 1.0f : 0.0f;
        arrival = 0.0f;
    }
    clock_time += wish.calm ? 0.0f : seconds;
    update_season(seconds);
    update_focus(seconds);
    for (int i = 0; i < 4; i++)
        ready[i] = nearer(ready[i], wish.ready[i], 5.0f * speed, seconds);
    lamp = nearer(lamp, wish.lamp ? 1.0f : 0.10f, 7.0f * speed, seconds);
    outside = nearer(outside, wish.open ? 1.0f : eased(wish.ready[wish.chosen]), 2.6f * speed, seconds);
    away = nearer(away, wish.away ? 1.0f : 0.0f, 14.0f * speed, seconds);
    arrival = clamped(arrival + seconds / (wish.calm ? 0.01f : 0.7f));
    ride += seconds;
    if (ride > seasons[to_season].rider_seconds && flight < 0.0f)
        ride = -PAUSE;
    if (flight > 0.0f || (flight == 0.0f && flight_can_start()))
        flight += seconds;
    if (flight > FLIGHT_END)
        flight_end();
}

static float flicker(void)
{
    float t = clock_time;
    return 1.0f + 0.030f * sinf(t * 7.3f) * sinf(t * 2.1f) + 0.022f * sinf(t * 13.7f + sinf(t * 3.1f)) + 0.012f * sinf(t * 29.0f);
}

static void season_colors(const float *a, const float *b, float *out)
{
    float amount = wipe > 0.0f ? eased(wipe) : 0.0f;
    for (int i = 0; i < 3; i++)
        out[i] = mixed(a[i], b[i], amount);
}

static float ground(const season_t *season, float x)
{
    float at = SDL_clamp((x + 0.2f) * 10.0f, 0.0f, PATH - 1.001f);
    int i = (int)at;
    return mixed(season->path[i], season->path[i + 1], at - (float)i);
}

static void place_of(const season_t *season, SDL_FRect opening, float *place)
{
    const float from[2] = {opening.x, opening.y}, size[2] = {opening.w, opening.h};
    float flown = eased((flight - 0.7f) / 1.1f), closer = 1.0f + 0.05f * SDL_max(flight - FLIGHT_END, 0.0f);
    place[0] = mixed(season->place[0], 0.5f - 0.5f * closer, flown);
    place[1] = mixed(season->place[1], 0.56f - 0.56f * closer, flown);
    place[2] = SDL_max(mixed(season->place[2], closer, flown), SDL_max(size[0], size[1]));
    for (int i = 0; i < 2; i++)
        place[i] = SDL_clamp(place[i], from[i] + size[i] - place[2], from[i]);
}

static void set_season(const season_t *season, int number, int side, SDL_FRect opening)
{
    char name[16];
    const char *const names[] = {"season", "air", "sun"};
    const float *const values[] = {season->season, season->air, season->sun};
    float place[3];
    for (int i = 0; i < 3; i++) {
        SDL_snprintf(name, sizeof name, "%s%d", names[i], side);
        gl_numbers(name, i ? 3 : 4, 1, values[i]);
    }
    place_of(season, opening, place);
    SDL_snprintf(name, sizeof name, "place%d", side);
    gl_numbers(name, 3, 1, place);
    SDL_snprintf(name, sizeof name, "picture%d", side);
    gl_bind(name, side * 2, &vista[number]);
    SDL_snprintf(name, sizeof name, "depth%d", side);
    gl_bind(name, side * 2 + 1, &depth[number]);
}

static void draw_flakes(const season_t *season, SDL_FRect opening, float amount)
{
    const float area[] = {opening.x - 0.03f, opening.y - 0.03f, opening.w + 0.06f, opening.h + 0.06f};
    const float light[] = {season->flakes[0] * (0.35f + outside * 0.65f), season->flakes[1] * (0.35f + outside * 0.65f),
                           season->flakes[2] * (0.35f + outside * 0.65f)};
    gl_use(flake_program);
    gl_number("time", clock_time + 40.0f);
    gl_number("kind", season->season[3]);
    gl_number("push", flight > 0.0f ? eased(flight / FLIGHT_END) * 1.2f : 0.0f);
    gl_number("amount", amount * outside);
    gl_numbers("area", 4, 1, area);
    gl_numbers("light", 3, 1, light);
    gl.BindVertexArray(flake_array);
    gl.DrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, season->flake_count);
}

static void draw_view(SDL_FRect opening, int width, int height)
{
    const season_t *a = &seasons[from_season], *b = &seasons[to_season];
    float flown = flight > 0.0f ? eased(flight / FLIGHT_END) : 0.0f, w = (float)width, h = (float)height, place[3];
    float along = flight >= 0.0f ? -0.10f + (flight - 0.5f) * 0.31f : ride < 0.0f ? -1.0f : -0.14f + clamped(ride / b->rider_seconds) * 1.28f;
    const float rider_now[] = {along, ground(b, along) + 0.035f * flown, b->rider_width * mixed(1.0f, 1.25f, flown),
                               (float)((int)(clock_time * FRAMES_A_SECOND) % STRIDE)};
    place_of(b, opening, place);
    gl_draw_to(&view);
    glEnable(GL_SCISSOR_TEST);
    glScissor((int)((opening.x - 0.01f) * w), (int)((1.0f - opening.y - opening.h - 0.02f) * h), (int)((opening.w + 0.02f) * w),
              (int)((opening.h + 0.04f) * h));
    gl_use(vista_program);
    set_season(a, from_season, 0, opening);
    set_season(b, to_season, 1, opening);
    gl_bind("riderColor", 4, &rider[0]);
    gl_bind("riderShape", 5, &rider[1]);
    gl_number("time", clock_time);
    gl_number("wipe", wipe);
    gl_number("riderSide", wipe > 0.0f ? 1.0f : 0.0f);
    gl_number("riderLod", SDL_max(0.0f, log2f(630.0f / (rider_now[2] * place[2] * w))));
    gl_number("riderDepth", b->rider_depth * mixed(1.0f, 0.7f, flown));
    gl_number("outside", outside);
    gl_numbers("jacket", 3, 1, b->jacket);
    gl_numbers("ride", 4, 1, rider_now);
    gl_square();
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    if (wipe > 0.0f)
        draw_flakes(a, opening, 1.0f - eased(wipe * 2.0f));
    draw_flakes(b, opening, wipe > 0.0f ? eased(wipe * 2.0f - 0.6f) : 1.0f);
    glDisable(GL_BLEND);
    glDisable(GL_SCISSOR_TEST);
}

static void draw_room(const float *sky, const float *beam, float light)
{
    static const char *const names[] = {"roomSky", "roomSun", "roomLamp", "roomFill", "roomNormal", "roomColor"};
    static const char *const medals[] = {"medalSky", "medalSun", "medalLamp", "medalFill"};
    const float glow[] = {focus[0], focus[1], strength * 0.85f * (1.0f - away)};
    gl_draw_to(&stage_picture);
    gl_use(room_program);
    for (int i = 0; i < 6; i++)
        gl_bind(names[i], i, &room[i]);
    for (int i = 0; i < 4; i++)
        gl_bind(medals[i], 6 + i, &medal[i]);
    gl_bind("mask", 10, &mask);
    gl_bind("view", 11, &view.color);
    gl_numbers("skyColor", 3, 1, sky);
    gl_numbers("sunColor", 3, 1, beam);
    gl_numbers("glow", 3, 1, glow);
    gl_numbers("hot", 1, PLACES + 1, hot);
    gl_numbers("ready", 1, 4, ready);
    gl_number("lamp", light);
    gl_number("outside", outside);
    gl_number("chosen", (float)to_season);
    gl_number("time", clock_time);
    gl_square();
}

static void draw_sashes(const float *sky, float light)
{
    float amount = wipe > 0.0f ? eased(wipe) : 1.0f;
    float frost = (from_season == 1 ? 1.0f - amount : 0.0f) + (to_season == 1 ? amount : 0.0f);
    gl_use(sash_program);
    gl_bind("sashIn", 0, &sash[0]);
    gl_bind("sashOut", 1, &sash[1]);
    gl_numbers("skyColor", 3, 1, sky);
    gl_number("lamp", light);
    gl_number("outside", outside);
    gl_number("frost", from_season == to_season && to_season == 1 ? 1.0f : frost);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    gl_square();
    glDisable(GL_BLEND);
}

static void draw_flight(const float *sky, const float *beam, float light)
{
    flight_show(flight);
    gl_draw_to(&flight_picture);
    gl_use(flight_program);
    gl_bind("view", 0, &view.color);
    gl_bind("live", 1, &stage_picture.color);
    gl_bind("mask", 2, &mask);
    flight_bind(flight, 3);
    gl_numbers("skyColor", 3, 1, sky);
    gl_numbers("sunColor", 3, 1, beam);
    gl_numbers("ready", 1, 4, ready);
    gl_number("lamp", light);
    gl_number("fresh", clamped(flight / 0.15f));
    gl_square();
}

static void blur(const texture_t *picture, target_t pair[2], float reach)
{
    const texture_t *from = picture;
    gl_use(blur_program);
    for (int i = 0; i < 2; i++) {
        const float step[] = {i ? 0.0f : reach / (float)pair[0].color.width, i ? reach / (float)pair[0].color.height : 0.0f};
        gl_draw_to(&pair[i]);
        gl_bind("picture", 0, from);
        gl_numbers("reach", 2, 1, step);
        gl_square();
        from = &pair[i].color;
    }
}

static bool make_targets(int width, int height)
{
    bool ok = gl_target(&view, width, height, GL_RGBA16F) && gl_target(&stage_picture, width, height, GL_RGBA16F) &&
              gl_target(&flight_picture, width, height, GL_RGBA16F);
    for (int i = 0; i < 2; i++)
        ok = ok && gl_target(&soft[i], width / 4, height / 4, GL_RGBA16F) &&
             gl_target(&softer[i], width / 8, height / 8, GL_RGBA16F);
    return ok;
}

bool scene_draw(int width, int height, SDL_FRect stage)
{
    int w = (int)stage.w, h = (int)stage.h;
    float sky[3], beam[3], light = lamp * flicker() * (1.0f + 0.22f * hot[PLACE_LAMP + 1]) * 1.02f;
    const target_t *drawn = &stage_picture;
    if (!make_targets(w, h))
        return false;
    season_colors(seasons[from_season].sky, seasons[to_season].sky, sky);
    season_colors(seasons[from_season].beam, seasons[to_season].beam, beam);
    draw_view(flight_opening(SDL_max(flight, 0.0f)), w, h);
    if (flight < 0.15f) {
        draw_room(sky, beam, light);
        draw_sashes(sky, light);
    }
    if (flight > 0.0f && flight < FLIGHT_END) {
        draw_flight(sky, beam, light);
        drawn = &flight_picture;
    } else if (flight > 0.0f) {
        drawn = &view;
    }
    blur(&drawn->color, soft, 1.0f);
    blur(&soft[1].color, softer, 1.4f);
    gl.BindFramebuffer(GL_FRAMEBUFFER, gl_window);
    glViewport(0, 0, width, height);
    glClearColor(0.02f, 0.016f, 0.012f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glViewport((int)stage.x, height - (int)stage.y - h, w, h);
    gl_use(finish_program);
    gl_bind("picture", 0, &drawn->color);
    gl_bind("soft", 1, &soft[1].color);
    gl_bind("softer", 2, &softer[1].color);
    gl_number("away", away);
    gl_number("dark", eased(arrival) * (flight < 0.0f ? 1.0f : 1.0f - eased((flight - FADE_FROM) / FADE)));
    gl_number("bright", 1.0f + 0.75f * eased((flight - 1.15f) / 0.6f) * (1.0f - eased((flight - 1.75f) / 0.9f)));
    gl_square();
    return true;
}
