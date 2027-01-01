#include "scene.h"

#include <math.h>

#include "artwork.h"
#include "draw.h"
#include "games.h"
#include "gl.h"
#include "log.h"
#include "phrases.h"
#include "pictures.h"
#include "preferences.h"
#include "ribbon.h"
#include "ui.h"
#include "work.h"

#define CLOSED 112.0f
#define WIDE 868.0f
#define PANEL 356.0f
#define PICTURE 562.5f
#define RIDER 116.0f
#define HEAD 316.0f
#define INK 13.0f
#define UNFOLDING 1.30f
#define RIDING 2.00f
#define COVER 1.01f
#define CLOSER 0.14f
#define LIFTING 0.50f
#define LIFTED (-340.0f)
#define CURTAIN 0.42f
#define RETURNING 1.5f
#define MEDAL_ASIDE 84.0f

typedef struct {
    const char *mask, *sky[4], *leaf[2], *haze, *light, *rim, *stroke;
    float sun[3], peaks, sway, fog, ridge[10], focus, shift;
} season_t;

typedef struct {
    float middle, head, tall;
    SDL_FPoint rider;
} art_t;

static const season_t seasons[GAMES] = {
    {"autumn.png", {"#1b2b6c", "#5d58a8", "#ea6a7e", "#ffb985"}, {"#b9582a", "#461a18"}, "#3fc48c", "#ffdcae", "#2f9c74", "#3fbf8a",
     {452, 236, 58}, 0.3f, 0.8f, 1.0f, {0.700f, 0.030f, 5.0f, 0.4f, 0.012f, 13.0f, 2.0f, 0.004f, 31.0f, 0.7f}, 420, 0},
    {"winter.png", {"#0f1250", "#4a28ac", "#b457cc", "#ffa4b6"}, {"#e2e4ff", "#9c94f0"}, "#ff9fc4", "#f4ecff", "#7f78ee", "#9a5cf5",
     {330, 150, 34}, 1.0f, 0.25f, 0.0f, {0.735f, 0.028f, 4.3f, 2.6f, 0.014f, 11.0f, 0.3f, 0.004f, 37.0f, 1.1f}, 300, 0},
    {"spring.png", {"#0a3a98", "#1a7fce", "#3dbcd6", "#aee9d2"}, {"#f6b3d2", "#c96a9e"}, "#3ccfa4", "#fffbe0", "#e07fb4", "#ff86bd",
     {250, 470, 30}, 0.15f, 0.9f, 0.0f, {0.745f, 0.020f, 4.0f, 5.0f, 0.010f, 12.0f, 1.2f, 0.003f, 29.0f, 0.2f}, 395, 0},
    {"summer.png", {"#7c0f1c", "#dc2f18", "#ff8428", "#ffe48c"}, {"#ffb040", "#c8401c"}, "#ff7a2c", "#fff0a8", "#c8361a", "#ff5a26",
     {265, 430, 82}, 0.55f, 0.8f, 0.0f, {0.715f, 0.022f, 3.6f, 1.0f, 0.010f, 10.0f, 4.0f, 0.003f, 33.0f, 2.2f}, 395, 95},
};
static const art_t arts[GAMES] = {
    {0.405f, 0.515f, 0.120f, {0.40f, 0.60f}}, {0.305f, 0.484f, 0.158f, {0.36f, 0.45f}},
    {0.350f, 0.622f, 0.128f, {0.38f, 0.58f}}, {0.535f, 0.511f, 0.149f, {0.52f, 0.60f}},
};

static texture_t masks[GAMES];
static GLuint program;
static float opened[GAMES], reveal[GAMES], wake[GAMES], painting[GAMES], edges[GAMES + 1];
static float passed, away, leaving, wait_for_fall;
static bool gone, first = true, had_medal;
static int shown_game;

static float ease(float value)
{
    value = SDL_clamp(value, 0.0f, 1.0f);
    return value * value * (3.0f - 2.0f * value);
}

static float glide(float value)
{
    value = SDL_clamp(value, 0.0f, 1.0f);
    return value * value * value * (value * (value * 6.0f - 15.0f) + 10.0f);
}

static float unfolded(void)
{
    return glide(leaving / UNFOLDING);
}

static float nearer(float now, float goal, float speed, float seconds)
{
    return goal + (now - goal) * expf(-speed * seconds);
}

bool scene_start(void)
{
    picture_t pictures[GAMES];
    for (int i = 0; i < GAMES; i++) {
        pictures[i] = (picture_t){seasons[i].mask, &masks[i], true, NULL};
        painting[i] = -1.0f;
    }
    program = gl_program("screen.vert", "sky.frag");
    return program && pictures_load(pictures, GAMES);
}

SDL_FColor scene_color(int game)
{
    return draw_color(seasons[game].stroke, 1.0f);
}

static bool is_read(int game)
{
    return work.state == WORK_RUNNING && work.game == game;
}

static void update_game(int game, float seconds, bool calm)
{
    bool here = games[game].state != GAME_MISSING;
    float fast = calm ? 60.0f : 1.0f;
    opened[game] = nearer(opened[game], game == preferences.game ? 1.0f : 0.0f, 8.0f * fast, seconds);
    if (is_read(game)) {
        painting[game] = painting[game] < 0.0f ? wake[game] : painting[game];
        painting[game] = nearer(painting[game], 0.02f + 0.96f * work_progress(), 1.4f * fast, seconds);
    } else if (painting[game] >= 0.0f) {
        painting[game] += seconds * fast * (here ? 0.7f : -1.3f);
        if (painting[game] >= 1.0f || painting[game] < 0.0f) {
            wake[game] = painting[game] >= 1.0f ? 1.0f : 0.0f;
            painting[game] = -1.0f;
        }
    } else {
        wake[game] = first ? (float)here : nearer(wake[game], here ? 1.0f : 0.0f, 4.0f * fast, seconds);
    }
    if (artworks[game].shown && painting[game] < 0.0f)
        reveal[game] = SDL_min(reveal[game] + seconds * fast / 1.6f, 1.0f);
    else
        reveal[game] = artworks[game].shown ? SDL_max(reveal[game] - seconds * fast / 0.5f, 0.0f) : 0.0f;
}

static void update_ribbon(float seconds, bool calm)
{
    bool medal = artworks[preferences.game].shown && painting[preferences.game] < 0.0f && reveal[preferences.game] > 0.6f;
    if (medal && (!had_medal || shown_game != preferences.game)) {
        ribbon_drop();
        wait_for_fall = calm ? 0.0f : had_medal ? 0.28f : 0.1f;
    }
    had_medal = medal;
    shown_game = preferences.game;
    wait_for_fall -= seconds;
    if (wait_for_fall <= 0.0f)
        ribbon_update(seconds, calm);
}

static void lay_out(void)
{
    float unfold = unfolded(), closed = CLOSED * (1.0f - unfold), wide = WIDE + (STAGE_WIDTH - WIDE) * unfold, total = 0.0f;
    for (int i = 0; i < GAMES; i++)
        total += opened[i];
    edges[0] = -WIDE * ease(away);
    for (int i = 0; i < GAMES; i++)
        edges[i + 1] = edges[i] + closed + (wide - GAMES * closed) * opened[i] / total;
}

void scene_update(float seconds, bool settings, bool calm)
{
    passed += calm ? 0.0f : seconds;
    if (first)
        opened[preferences.game] = 1.0f;
    for (int i = 0; i < GAMES; i++)
        update_game(i, seconds, calm);
    away = nearer(away, settings ? 1.0f : 0.0f, calm ? 600.0f : 9.0f, seconds);
    if (SDL_fabsf(away - SDL_roundf(away)) < 0.002f)
        away = SDL_roundf(away);
    if (gone)
        leaving = SDL_min(leaving + seconds * (calm ? 20.0f : 1.0f), RIDING);
    else
        leaving = SDL_max(leaving - seconds * (calm ? 20.0f : RETURNING), 0.0f);
    update_ribbon(seconds, calm);
    lay_out();
    first = false;
}

void scene_leave(void)
{
    gone = true;
}

void scene_come_back(void)
{
    gone = false;
    leaving = SDL_min(leaving, UNFOLDING);
}

void scene_hurry(void)
{
    leaving = SDL_max(leaving, RIDING - CURTAIN);
}

bool scene_gone(void)
{
    return gone && leaving >= RIDING;
}

float scene_leaving(void)
{
    return leaving;
}

float scene_away(void)
{
    return ease(away);
}

int scene_strip(SDL_FPoint pointer)
{
    for (int i = 0; i < GAMES; i++)
        if (away <= 0.0f && pointer.y >= 0.0f && pointer.y < STAGE_HEIGHT && pointer.x >= edges[i] && pointer.x < edges[i + 1])
            return i;
    return -1;
}

static void send_color(const char *name, const char *const *hexes, int count)
{
    float values[12];
    for (int i = 0; i < count; i++) {
        SDL_FColor color = draw_color(hexes[i], 1.0f);
        values[i * 3] = powf(color.r, 2.2f);
        values[i * 3 + 1] = powf(color.g, 2.2f);
        values[i * 3 + 2] = powf(color.b, 2.2f);
    }
    gl_numbers(name, 3, count, values);
}

static bool cut(float left, float right, SDL_FRect area, int height)
{
    float scale = area.w / STAGE_WIDTH;
    int from = (int)floorf(area.x + SDL_max(left, 0.0f) * scale), to = (int)ceilf(area.x + SDL_min(right, STAGE_WIDTH) * scale);
    if (to <= from)
        return false;
    glScissor(from, height - (int)(area.y + area.h), to - from, (int)area.h);
    return true;
}

static SDL_FRect unfolding_place(const art_t *art, float left)
{
    float unfold = unfolded(), whole = STAGE_WIDTH / PICTURE * COVER, size = 1.0f + (whole - 1.0f) * unfold, w = PICTURE * size, h = STAGE_HEIGHT * size;
    float top = (0.56f - art->rider.y * whole) * STAGE_HEIGHT * unfold, closer = 1.0f + CLOSER * glide(leaving / (RIDING * 1.35f));
    SDL_FPoint rider = {left + art->rider.x * w, top + art->rider.y * h};
    return (SDL_FRect){rider.x - art->rider.x * w * closer, rider.y - art->rider.y * h * closer, w * closer, h * closer};
}

static SDL_FRect picture_place(int game, float open, float left, float right)
{
    const art_t *art = &arts[game];
    float closed = RIDER / (art->tall * STAGE_HEIGHT), size = closed + (1.0f - closed) * open, middle = (left + right) / 2.0f;
    if (game == preferences.game && leaving > 0.0f)
        return unfolding_place(art, left);
    float x = (middle - art->middle * PICTURE * closed) * (1.0f - open) + left * open, y = (HEAD - art->head * STAGE_HEIGHT * closed) * (1.0f - open);
    return (SDL_FRect){x, y, PICTURE * size, STAGE_HEIGHT * size};
}

static void draw_strip(int game, SDL_FRect area, int height)
{
    const season_t *season = &seasons[game];
    float left = edges[game], right = edges[game + 1], open = ease((right - left - CLOSED) / (WIDE - 4.0f * CLOSED)), middle = (left + right) / 2.0f;
    if (!cut(left, right, area, height))
        return;
    bool outer = game == 0 && area.x < 1.0f, last = game == preferences.game && leaving > 0.0f, stays = artworks[game].shown;
    float hide = last ? 1.0f - unfolded() : 1.0f, ink = (INK + INK * open) * hide;
    SDL_FRect place = picture_place(game, open, left, right);
    const float edge[] = {left, right, outer ? 0.0f : ink, ink}, rim[] = {outer ? 0.0f : open * hide, open * (1.0f - reveal[game]) * hide};
    const float picture[] = {place.x, place.y, place.w, place.h};
    const struct {
        const char *name;
        float value;
    } numbers[] = {
        {"tone", open}, {"time", passed + (float)game * 100.0f}, {"kind", (float)game}, {"peaks", season->peaks}, {"sway", season->sway},
        {"fog", season->fog}, {"wake", wake[game]}, {"work", painting[game]}, {"reveal", reveal[game]}, {"hasArt", stays ? 1.0f : 0.0f},
        {"origin", (middle - season->focus) * (1.0f - open) + (left - season->shift) * open}, {"panel", 0.0f}, {"span", right - left},
        {"floorInk", 104.0f * (1.0f - ease((right - left - CLOSED) / 130.0f)) * (leaving > 0.0f ? hide : 1.0f)},
        {"grey", games[game].state == GAME_READ && painting[game] < 0.0f ? 1.0f - open : 0.0f},
    };
    gl_bind("mask", 0, &masks[game]);
    gl_bind("art", 1, stays ? &artworks[game].picture : &masks[game]);
    send_color("sky", season->sky, 4);
    send_color("leaf", season->leaf, 2);
    send_color("haze", &season->haze, 1);
    send_color("sunColor", &season->light, 1);
    send_color("rim", &season->rim, 1);
    gl_numbers("sun", 3, 1, season->sun);
    gl_numbers("ridge", 1, 10, season->ridge);
    gl_numbers("edge", 4, 1, edge);
    gl_numbers("rimPower", 2, 1, rim);
    gl_numbers("artPlace", 4, 1, picture);
    for (size_t i = 0; i < SDL_arraysize(numbers); i++)
        gl_number(numbers[i].name, numbers[i].value);
    gl_square();
}

static void draw_settings(SDL_FRect area, int height)
{
    static const char *const blue = "#7f9fdc";
    float left = STAGE_WIDTH - (STAGE_WIDTH - PANEL) * ease(away);
    const float edge[] = {left, STAGE_WIDTH, 0.0f, 0.0f};
    if (away <= 0.0f || !cut(left, STAGE_WIDTH, area, height))
        return;
    send_color("rim", &blue, 1);
    gl_numbers("edge", 4, 1, edge);
    gl_number("time", passed);
    gl_number("kind", 0.0f);
    gl_number("panel", 1.0f);
    gl_square();
}

static void begin(int width, int height, SDL_FRect area)
{
    const float place[] = {area.x, area.y, area.w, area.h};
    gl.BindFramebuffer(GL_FRAMEBUFFER, gl_window);
    glViewport(0, 0, width, height);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    gl_use(program);
    gl_numbers("area", 4, 1, place);
    gl_number("height", (float)height);
    glEnable(GL_SCISSOR_TEST);
}

void scene_draw_torn(int width, int height, SDL_FRect area)
{
    away = 1.0f;
    begin(width, height, area);
    draw_settings(area, height);
    glDisable(GL_SCISSOR_TEST);
}

void scene_draw(int width, int height, SDL_FRect area)
{
    begin(width, height, area);
    for (int i = 0; i < GAMES; i++)
        draw_strip(i, area, height);
    draw_settings(area, height);
    glDisable(GL_SCISSOR_TEST);
}

static void draw_names(void)
{
    char state[48];
    int over = input.device == DEVICE_MOUSE ? scene_strip(input.pointer) : -1;
    for (int i = 0; i < GAMES; i++) {
        float shown = 1.0f - ease((edges[i + 1] - edges[i] - CLOSED) / 90.0f), middle = (edges[i] + edges[i + 1]) / 2.0f;
        if (is_read(i))
            SDL_snprintf(state, sizeof state, "%d %%", (int)(work_progress() * 100.0f));
        else
            SDL_strlcpy(state, phrase(games[i].state == GAME_MISSING ? SAY_NO_DISC_SHORT : games_waits(i) ? SAY_WAITS_SHORT : games[i].state == GAME_READ ? SAY_LATER : SAY_RIDERS), sizeof state);
        draw_fade(shown * (1.0f - ease(leaving / 0.2f)));
        draw_text(FONT_BOLD, 26.0f, middle, 662.0f, ALIGN_CENTER, i == over ? draw_color("#ccd4e4", 1.0f) : (SDL_FColor){1, 1, 1, 1}, phrase((phrase_t)(SAY_AUTUMN + i)));
        draw_text(FONT_TEXT, 15.0f, middle, 684.0f, ALIGN_CENTER, draw_color("#b9c2d6", 1.0f), state);
    }
}

void scene_draw_front(void)
{
    float lift = SDL_min(leaving / LIFTING, 1.0f);
    draw_names();
    draw_fade(1.0f);
    if (had_medal && wait_for_fall <= 0.0f && lift < 1.0f)
        ribbon_draw(preferences.game, (SDL_FPoint){edges[preferences.game + 1] - MEDAL_ASIDE, LIFTED * lift * lift}, scene_color(preferences.game));
    draw_fade(1.0f);
}
