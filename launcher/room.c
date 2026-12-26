#include "room.h"

#include "draw.h"
#include "games.h"
#include "panel.h"
#include "phrases.h"
#include "preferences.h"
#include "ui.h"
#include "work.h"

#define NOTICE_TIME 9.0f

static const SDL_FColor cream = {0.97f, 0.93f, 0.83f, 1}, gold = {1.0f, 0.80f, 0.44f, 1}, ink = {0.07f, 0.05f, 0.03f, 1};
static const SDL_FColor pale = {0.95f, 0.90f, 0.78f, 1}, shade = {0, 0, 0, 0.72f};

static char notice[256];
static float notice_left;

void room_notice(const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    SDL_vsnprintf(notice, sizeof notice, format, arguments);
    va_end(arguments);
    notice_left = NOTICE_TIME;
}

static SDL_FColor between(SDL_FColor a, SDL_FColor b, float amount)
{
    return (SDL_FColor){a.r + (b.r - a.r) * amount, a.g + (b.g - a.g) * amount, a.b + (b.b - a.b) * amount, a.a + (b.a - a.a) * amount};
}

static float written(font_t font, float size, float x, float baseline, SDL_FColor color, const char *text)
{
    draw_text(font, size, x + 1.0f, baseline + 1.4f, ALIGN_CENTER, shade, text);
    draw_text(font, size, x, baseline + 0.6f, ALIGN_CENTER, draw_faded(shade, 0.6f), text);
    return draw_text(font, size, x, baseline, ALIGN_CENTER, color, text);
}

static int percent(void)
{
    return (int)(work_progress() * 100.0f);
}

static void draw_games(void)
{
    char text[64];
    const char *picture;
    for (int i = 0; i < GAMES; i++) {
        const game_t *game = &games[i];
        const SDL_FRect *thing = &places[i].thing;
        float x = i == 1 ? 252.4f : thing->x + thing->w / 2, warm = ui_warmth(PLACE_GAME + i + 1);
        bool chosen = preferences.game == i, reading = work.state == WORK_RUNNING && work.game == i;
        SDL_FColor color = between(game->state != GAME_PLAYABLE && !reading ? pale : cream, gold, SDL_max(warm, chosen ? 1.0f : 0.0f));
        float width = written(FONT_TITLE, 20.0f, x, 379.0f, color, game->name);
        if (chosen)
            draw_box((SDL_FRect){x - width / 2, 384.5f, width, 1.6f}, 0.8f, 0, gold);
        if (reading)
            SDL_snprintf(text, sizeof text, phrase(SAY_READING), percent());
        else
            SDL_strlcpy(text, game->state == GAME_MISSING ? phrase(SAY_MISSING) : game->state == GAME_READ ? phrase(SAY_NOT_PLAYABLE) : "", sizeof text);
        if (text[0])
            written(FONT_TEXT, 15.5f, x, 401.0f, pale, text);
        if (warm > 0.02f && ui_shows_button(&picture))
            draw_prompt(picture, x + 48.0f, 330.0f, 30.0f, warm);
    }
}

static void draw_plates(void)
{
    static const phrase_t names[] = {SAY_SAVES, SAY_SOUND, SAY_PICTURE, SAY_CONTROLS, SAY_LANGUAGE, SAY_DISC, SAY_LAMP, SAY_ABOUT};
    const char *picture;
    for (int place = PLACE_SAVES; place <= PLACE_ABOUT; place++) {
        SDL_FRect plate = places[place].plate, inner = {plate.x + 1.5f, plate.y + 1.5f, plate.w - 3.0f, plate.h - 3.0f};
        float warm = ui_warmth(place + 1);
        bool on_shelf = place <= PLACE_PICTURE;
        draw_box(inner, 2.0f, 0, draw_faded(gold, warm));
        inner.x += 4.0f;
        inner.w -= 8.0f;
        draw_label(FONT_BOLD, 17.0f, inner, ALIGN_CENTER, between(cream, ink, warm), phrase(names[place - PLACE_SAVES]));
        if (warm > 0.02f && ui_shows_button(&picture))
            draw_prompt(picture, on_shelf ? plate.x + plate.w / 2 : plate.x + plate.w + 17.0f,
                        on_shelf ? plate.y + plate.h + 19.0f : plate.y + plate.h / 2, 28.0f, warm);
    }
}

static void sign_text(char *text, char *below, size_t size)
{
    const game_t *game = &games[preferences.game];
    if (work.state == WORK_RUNNING && work.game == preferences.game) {
        SDL_snprintf(text, size, phrase(SAY_READING), percent());
        SDL_strlcpy(below, phrase(SAY_SEE_STEPS), size);
    } else if (game->state == GAME_MISSING) {
        SDL_strlcpy(text, phrase(SAY_LOAD_DISC), size);
        SDL_snprintf(below, size, phrase(SAY_NO_DISC), game->name);
    } else if (game->state == GAME_READ) {
        SDL_strlcpy(text, phrase(SAY_NOT_PLAYABLE), size);
        SDL_snprintf(below, size, phrase(SAY_NO_PROGRAM), game->name);
    } else {
        SDL_strlcpy(text, phrase(SAY_RIDE), size);
        if (game->save_count)
            SDL_snprintf(below, size, phrase(SAY_CONTINUE), game->saves[0].name, phrases_date(game->saves[0].time));
        else
            SDL_strlcpy(below, phrase(SAY_NEW_GAME), size);
    }
}

static void draw_sign(void)
{
    char text[128], below[160];
    const char *picture;
    const SDL_FRect *sign = &places[PLACE_SIGN].plate;
    float warm = ui_warmth(PLACE_SIGN + 1);
    SDL_FRect inner = {sign->x + 9, sign->y + 7, sign->w - 18, sign->h - 14};
    sign_text(text, below, sizeof text);
    draw_box(inner, 2.0f, 0, draw_faded(gold, warm));
    draw_label(FONT_TITLE, 34.0f, (SDL_FRect){sign->x + 40, sign->y + 5, sign->w - 80, 38}, ALIGN_CENTER, between(cream, ink, warm), text);
    draw_label(FONT_TEXT, 15.5f, (SDL_FRect){sign->x + 26, sign->y + 41, sign->w - 52, 19}, ALIGN_CENTER, between(cream, ink, warm), below);
    if (warm > 0.02f && ui_shows_button(&picture))
        draw_prompt(picture, sign->x - 21.0f, sign->y + sign->h / 2, 34.0f, warm);
}

static void draw_quit(void)
{
    const char *picture;
    const SDL_FRect *plate = &places[PLACE_QUIT].plate;
    float warm = ui_warmth(PLACE_QUIT + 1);
    draw_box((SDL_FRect){plate->x + 7, plate->y + 6, plate->w - 14, plate->h - 12}, 2.0f, 0, draw_faded(gold, warm));
    draw_label(FONT_TITLE, 27.0f, *plate, ALIGN_CENTER, between(cream, ink, warm), phrase(SAY_QUIT));
    if (warm > 0.02f && ui_shows_button(&picture))
        draw_prompt(picture, plate->x - 20.0f, plate->y + plate->h / 2, 32.0f, warm);
}

static void draw_notice(float seconds)
{
    if (notice_left <= 0.0f)
        return;
    notice_left -= seconds;
    float amount = SDL_clamp(SDL_min(notice_left, NOTICE_TIME - notice_left) * 4.0f, 0.0f, 1.0f);
    float width = draw_text_width(FONT_BOLD, 18.0f, notice) + 44.0f;
    SDL_FRect area = {STAGE_WIDTH / 2 - width / 2, 104.0f, width, 40.0f};
    draw_box(area, 4.0f, 0, draw_faded((SDL_FColor){0.03f, 0.05f, 0.035f, 0.94f}, amount));
    draw_box(area, 4.0f, 1.0f, draw_faded(gold, amount));
    draw_label(FONT_BOLD, 18.0f, area, ALIGN_CENTER, draw_faded(cream, amount), notice);
}

static room_action_t activate(int place)
{
    const game_t *game = &games[preferences.game];
    switch (place) {
    case PLACE_SIGN:
        if (work.state != WORK_IDLE && work.game == preferences.game && game->state != GAME_PLAYABLE) {
            panel_open(TAB_DISC);
        } else if (game->state == GAME_PLAYABLE) {
            return ROOM_PLAY;
        } else {
            panel_open(TAB_DISC);
            if (game->state == GAME_MISSING)
                panel_ask_source(preferences.game);
        }
        break;
    case PLACE_SAVES: panel_open(TAB_SAVES); break;
    case PLACE_SOUND: panel_open(TAB_SOUND); break;
    case PLACE_PICTURE: panel_open(TAB_PICTURE); break;
    case PLACE_CONTROLS: panel_open(TAB_CONTROLS); break;
    case PLACE_LANGUAGE: panel_open(TAB_LANGUAGE); break;
    case PLACE_DISC: panel_open(TAB_DISC); break;
    case PLACE_ABOUT: panel_open(TAB_ABOUT); break;
    case PLACE_LAMP:
        preferences.lamp = !preferences.lamp;
        preferences_save();
        break;
    case PLACE_QUIT: return ROOM_QUIT;
    default:
        if (preferences.game != place) {
            preferences.game = place;
            preferences_save();
        }
        break;
    }
    return ROOM_NOTHING;
}

room_action_t room_draw(scene_wish_t *wish, bool active, float opacity, float seconds)
{
    room_action_t action = ROOM_NOTHING;
    int under = scene_place_at(input.pointer.x, input.pointer.y);
    if (active) {
        ui_begin(LAYER_ROOM, seconds);
        for (int i = 0; i < PLACES; i++) {
            SDL_FRect area;
            SDL_GetRectUnionFloat(&places[i].thing, &places[i].plate, &area);
            if (ui_target(i + 1, area, under == i) && !action)
                action = activate(i);
        }
        if (input.back)
            ui_focus(LAYER_ROOM, PLACE_QUIT + 1);
        ui_end();
        if (panel_is_open())
            input.clicked = input.confirm = input.back = false;
    }
    wish->hot = active ? ui_focused() - 1 : -1;
    wish->chosen = preferences.game;
    wish->lamp = preferences.lamp;
    for (int i = 0; i < GAMES; i++) {
        bool reading = work.state == WORK_RUNNING && work.game == i;
        wish->ready[i] = reading ? work_progress() * 0.99f : games[i].state == GAME_PLAYABLE ? 1.0f : 0.0f;
    }
    wish->open = games[preferences.game].state != GAME_MISSING && !(work.state == WORK_RUNNING && work.game == preferences.game);
    draw_look(opacity, 1.0f);
    draw_games();
    draw_plates();
    draw_sign();
    draw_quit();
    draw_look(1.0f, 1.0f);
    draw_notice(seconds);
    return action;
}
