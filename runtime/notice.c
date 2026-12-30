#include "notice.h"

#include <stdio.h>
#include <windows.h>

#include "film.h"
#include "hud.h"
#include "packs.h"
#include "prompts.h"
#include "quality.h"
#include "settings.h"
#include "words.h"

#define SHORT 1600u
#define LONG 2600u
#define WIDTH 0.62f
#define HEIGHT 0.075f
#define AT 0.16f

typedef enum { NOTICE_NONE, NOTICE_SAVED, NOTICE_TEXTURES, NOTICE_RELOAD, NOTICE_PICTURE, NOTICE_MOOD } notice_t;

static notice_t shown;
static DWORD since;

static void say(notice_t notice)
{
    shown = notice;
    since = film_ticks();
}

void notice_saved(void)
{
    say(NOTICE_SAVED);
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

void notice_mood(void)
{
    say(NOTICE_MOOD);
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

void notice_show(float width, float height)
{
    char text[96];
    hud_show(width, height);
    if (shown == NOTICE_NONE || film_ticks() - since > (shown == NOTICE_SAVED ? SHORT : LONG)) {
        shown = NOTICE_NONE;
        return;
    }
    if (shown == NOTICE_SAVED)
        snprintf(text, sizeof text, "%s", word_of_game("SAVING_GAME", "Saving Game"));
    else if (shown == NOTICE_RELOAD)
        snprintf(text, sizeof text, packs_waiting() ? "%s: %s" : "%s", word(WORD_RELOAD), word(WORD_LOADING));
    else if (shown == NOTICE_PICTURE)
        describe_picture(text, sizeof text);
    else if (shown == NOTICE_MOOD)
        snprintf(text, sizeof text, "%s: %s", word(WORD_MOOD), word(settings.winter_mood ? WORD_ON : WORD_OFF));
    else
        describe_textures(text, sizeof text);
    prompts_add_caption(text, width / 2, height * AT, height * WIDTH, height * HEIGHT, true);
}
