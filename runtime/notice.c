#include "notice.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <windows.h>

#include "caption.h"
#include "display.h"
#include "engine.h"
#include "film.h"
#include "hud.h"
#include "packs.h"
#include "options.h"
#include "photo.h"
#include "pointer.h"
#include "prompts.h"
#include "quality.h"
#include "settings.h"
#include "spacing.h"
#include "trial.h"
#include "words.h"

#define LONG 2600u
#define HEIGHT 0.075f
#define AT 0.16f
#define AT_COMPETITION 0.225f
#define AT_TOP 0.085f
#define SIGN "bar_save"
#define SIGN_SIZE 0.05f
#define SMALL_SIGN 0.045f
#define SMALL_ASIDE 0.029f
#define SHADE_ASIDE 0.06f
#define BAR_TOP 0.885f
#define BLINK 860u
#define FAINT 0.2f
#define SOFT 180.0f

typedef enum { NOTICE_NONE, NOTICE_SAVED, NOTICE_SAVED_BY_ITSELF, NOTICE_TEXTURES, NOTICE_RELOAD, NOTICE_PICTURE, NOTICE_FILTER, NOTICE_TRIAL, NOTICE_PHOTO, NOTICE_NO_PHOTO, NOTICE_NOT_SAVED } notice_t;

static notice_t shown;
static DWORD since;
static float place = AT;

static void say(notice_t notice)
{
    shown = notice;
    since = film_ticks();
    place = engine_in_competition() ? AT_COMPETITION : AT;
}

void notice_saved(bool saved)
{
    say(saved ? NOTICE_SAVED : NOTICE_NOT_SAVED);
}

void notice_saved_by_itself(void)
{
    say(NOTICE_SAVED_BY_ITSELF);
}

void notice_textures(void)
{
    say(NOTICE_TEXTURES);
}

void notice_reload(void)
{
    say(NOTICE_RELOAD);
}

void notice_picture(void)
{
    say(NOTICE_PICTURE);
}

void notice_filter(void)
{
    say(NOTICE_FILTER);
}

void notice_trial(void)
{
    say(NOTICE_TRIAL);
}

void notice_photo(bool saved)
{
    say(saved ? NOTICE_PHOTO : NOTICE_NO_PHOTO);
}

static float sign_strength(DWORD age)
{
    float wave = 0.5f - 0.5f * SDL_cosf((float)(age % BLINK) / (float)BLINK * 2.0f * SDL_PI_F);
    float ends = SDL_min((float)age, (float)(LONG - SDL_min(age, LONG))) / SOFT;
    return (FAINT + (1.0f - FAINT) * wave) * SDL_min(ends, 1.0f);
}

static void show_small_sign(float width, float height, DWORD age)
{
    float size = height * SMALL_SIGN, strength = sign_strength(age), shade = SDL_max(size * SHADE_ASIDE, 1.0f);
    prompt_edges_t edges = prompts_edges(SIGN, size);
    float x = width - height * SMALL_ASIDE - edges.right, y = height * BAR_TOP - edges.tall * GAP_BETWEEN - edges.bottom;
    prompts_add_picture(SIGN "_dark", x + shade, y + shade, size, strength);
    prompts_add_picture(SIGN, x, y, size, strength);
}

static void show_text(const char *text, float width, float height, float at)
{
    prompts_add_caption(text, width / 2, height * at, caption_width(text, height * HEIGHT), height * HEIGHT, true);
}

static void show_saved(const char *text, float width, float height, DWORD age)
{
    float size = height * SIGN_SIZE;
    prompt_edges_t sign = prompts_edges(SIGN, size);
    float wide = caption_width(text, height * HEIGHT), more = sign.left + sign.right + sign.tall * GAP_INSIDE, edge = caption_width("", height * HEIGHT) / 2.0f;
    float left = (width - wide - more) / 2.0f;
    prompts_add_caption("", width / 2, height * place, wide + more, height * HEIGHT, true);
    prompts_add_caption(text, left + more + wide / 2.0f, height * place, wide, height * HEIGHT, false);
    prompts_add_picture(SIGN, left + edge + sign.left, height * place, size, SDL_min((float)SDL_min(age, LONG - SDL_min(age, LONG)) / SOFT, 1.0f));
}

static void describe_filter(char *text, size_t size)
{
    static const word_t names[FILTERS] = {WORD_OFF, WORD_SEASON, WORD_NOSTALGIA};
    snprintf(text, size, "%s: %s", word(WORD_FILTER), word(names[settings.filter]));
}

static void describe_trial(char *text, size_t size)
{
    static const word_t names[STRENGTHS] = {WORD_OFF, WORD_LIGHTLY, WORD_MEDIUM, WORD_HIGH, WORD_ULTRA};
    snprintf(text, size, "%s: %s", word(WORD_STRENGTH), word(names[settings_suggested()]));
}

static void describe_picture(char *text, size_t size)
{
    static const char *const names[EDITIONS] = {NULL, "Remastered", "Remastered+"};
    edition_t edition = quality_edition();
    if (edition == EDITION_ORIGINAL)
        snprintf(text, size, "%s: %s", word(WORD_PICTURE), word(WORD_ORIGINAL));
    else if (!settings.pack[0])
        snprintf(text, size, "%s: %s, %s: %s", word(WORD_PICTURE), names[edition], word(WORD_TEXTURES), word(packs_count() ? WORD_ORIGINAL : WORD_NO_PACKS));
    else
        snprintf(text, size, packs_waiting() ? "%s: %s, %s" : "%s: %s", word(WORD_PICTURE), names[edition], word(WORD_LOADING));
}

static void describe_textures(char *text, size_t size)
{
    if (!packs_count())
        snprintf(text, size, "%s: %s", word(WORD_TEXTURES), word(WORD_NO_PACKS));
    else if (settings.pack[0] && packs_waiting())
        snprintf(text, size, "%s: %s, %s", word(WORD_TEXTURES), settings.pack, word(WORD_LOADING));
    else
        snprintf(text, size, "%s: %s", word(WORD_TEXTURES), settings.pack[0] ? settings.pack : word(WORD_ORIGINAL));
}

void notice_wait(void)
{
    RECT area;
    if (options.original || pointer_focused())
        return;
    display_area(&area);
    prompts_clear();
    show_text(word(WORD_WAITS), (float)area.right, (float)area.bottom, engine_in_competition() ? AT_COMPETITION : AT_TOP);
}

void notice_show(float width, float height)
{
    char text[96];
    if (photo_is_due())
        return;
    hud_show(width, height);
    if (trial_runs()) {
        snprintf(text, sizeof text, "%s ...", word(WORD_TRIAL));
        show_text(text, width, height, place);
        return;
    }
    if (shown == NOTICE_NONE || film_ticks() - since > LONG) {
        shown = NOTICE_NONE;
        return;
    }
    if (shown == NOTICE_SAVED_BY_ITSELF) {
        show_small_sign(width, height, film_ticks() - since);
        return;
    }
    if (shown == NOTICE_SAVED)
        snprintf(text, sizeof text, "%s", word(WORD_SAVED));
    else if (shown == NOTICE_PHOTO || shown == NOTICE_NO_PHOTO)
        snprintf(text, sizeof text, "%s", word(shown == NOTICE_PHOTO ? WORD_PHOTO : WORD_NO_PHOTO));
    else if (shown == NOTICE_NOT_SAVED)
        snprintf(text, sizeof text, "%s", word(WORD_NOT_SAVED));
    else if (shown == NOTICE_RELOAD)
        snprintf(text, sizeof text, packs_waiting() ? "%s: %s" : "%s", word(WORD_RELOAD), word(WORD_LOADING));
    else if (shown == NOTICE_PICTURE)
        describe_picture(text, sizeof text);
    else if (shown == NOTICE_FILTER)
        describe_filter(text, sizeof text);
    else if (shown == NOTICE_TRIAL)
        describe_trial(text, sizeof text);
    else
        describe_textures(text, sizeof text);
    if (shown == NOTICE_SAVED)
        show_saved(text, width, height, film_ticks() - since);
    else
        show_text(text, width, height, place);
}
