#include "notice.h"

#include <stdio.h>
#include <windows.h>

#include "direct3d.h"
#include "options.h"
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
#define HALF_SECOND 500u
#define RATE_WIDTH 0.11f
#define RATE_HEIGHT 0.05f

typedef enum { NOTICE_NONE, NOTICE_SAVED, NOTICE_TEXTURES, NOTICE_RELOAD, NOTICE_PICTURE } notice_t;

static notice_t shown;
static DWORD since;

static void say(notice_t notice)
{
    shown = notice;
    since = GetTickCount();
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

static void describe_textures(char *text, size_t size)
{
    if (!packs_count())
        snprintf(text, size, "%s: %s", word(WORD_TEXTURES), word(WORD_NO_PACKS));
    else if (settings.pack[0] && packs_waiting())
        snprintf(text, size, "%s: %s, %s", word(WORD_TEXTURES), settings.pack, word(WORD_LOADING));
    else
        snprintf(text, size, "%s: %s", word(WORD_TEXTURES), settings.pack[0] ? settings.pack : word(WORD_ORIGINAL));
}

static void show_rate(float width, float height)
{
    static char text[16];
    static unsigned last_frames;
    static DWORD last;
    DWORD now = GetTickCount();
    if (now - last >= HALF_SECOND) {
        unsigned frames = direct3d_frames();
        snprintf(text, sizeof text, "%u", (unsigned)((frames - last_frames) * 1000u / (now - last)));
        last_frames = frames;
        last = now;
    }
    prompts_add_caption(text, width / 2.0f, height * RATE_HEIGHT * 0.7f, height * RATE_WIDTH, height * RATE_HEIGHT, true);
}

void notice_show(float width, float height)
{
    char text[96];
    if (settings.show_rate && !options.original)
        show_rate(width, height);
    if (shown == NOTICE_NONE || GetTickCount() - since > (shown == NOTICE_SAVED ? SHORT : LONG)) {
        shown = NOTICE_NONE;
        return;
    }
    if (shown == NOTICE_SAVED)
        snprintf(text, sizeof text, "%s", word_of_game("SAVING_GAME", "Saving Game"));
    else if (shown == NOTICE_RELOAD)
        snprintf(text, sizeof text, packs_waiting() ? "%s: %s" : "%s", word(WORD_RELOAD), word(WORD_LOADING));
    else if (shown == NOTICE_PICTURE)
        snprintf(text, sizeof text, "%s: %s", word(WORD_PICTURE), word(quality_is_plain() ? WORD_ORIGINAL : WORD_MODERN));
    else
        describe_textures(text, sizeof text);
    prompts_add_caption(text, width / 2, height * AT, height * WIDTH, height * HEIGHT, true);
}
