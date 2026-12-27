#include "wheel.h"

#include <math.h>
#include <stdio.h>
#include <windows.h>

#include "engine_info.h"
#include "focus.h"
#include "gamepad.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "pad_state.h"
#include "pages.h"
#include "pointer.h"
#include "prompts.h"
#include "saving.h"
#include "words.h"

#define ENTRIES 8
#define NONE (-1)
#define CIRCLE 6.2831853f
#define STICK 0.5f
#define SIZE 0.62f
#define MIDDLE 0.46f
#define NAME_WIDTH 0.215f
#define NAME_HEIGHT 0.082f
#define APPEARS 110.0f
#define SAID 1600
#define SAID_WIDTH 0.52f
#define SAID_HEIGHT 0.075f
#define SAID_AT 0.16f

typedef enum { DO_PAGE, DO_MENU, DO_SAVE } action_t;

static const struct {
    const char *key, *otherwise;
    word_t word;
    action_t action;
    int page;
} entries[ENTRIES] = {
    {"MAP", "Map", WORDS, DO_PAGE, 5},          {"GUI_QUESTLOG", "Quest Log", WORDS, DO_PAGE, 2}, {NULL, NULL, WORD_HORSE, DO_PAGE, 1},
    {"MEDALS", "Medals", WORDS, DO_PAGE, 3},    {"MAIN_MENU", "Main Menu", WORDS, DO_MENU, 0},    {NULL, NULL, WORD_HELP, DO_PAGE, 4},
    {"SAVE", "Save", WORDS, DO_SAVE, 0},        {NULL, NULL, WORD_RIDER, DO_PAGE, 0},
};

static bool open, refused;
static int chosen = NONE;
static DWORD opened, said;

int wheel_direction(float x, float y)
{
    if (hypotf(x, y) < STICK)
        return NONE;
    float turn = atan2f(x, -y) / CIRCLE * ENTRIES;
    return ((int)floorf(turn + 0.5f) + ENTRIES) % ENTRIES;
}

bool wheel_open(void)
{
    return open;
}

static void act(int number)
{
    if (options.seconds)
        log_line("wheel: %d", number);
    if (entries[number].action == DO_PAGE)
        pages_show(entries[number].page);
    else if (entries[number].action == DO_MENU)
        focus_open_menu();
    else if (saving_now())
        said = GetTickCount();
}

void wheel_update(const wheel_input_t *input, bool in_world)
{
    bool possible = in_world && pad_state.in_use && !options.original && !pages_open() && !focus_fills_screen() &&
                    !MEM32(engine_info.modal_window);
    if (!input->held)
        refused = false;
    if (!open) {
        if (!input->held || refused || !possible)
            return;
        open = true;
        opened = GetTickCount();
        chosen = NONE;
    }
    if (!possible || input->cancel) {
        open = false;
        refused = true;
        return;
    }
    if (input->held) {
        int direction = wheel_direction(input->x, input->y);
        if (direction != NONE && direction != chosen) {
            chosen = direction;
            gamepad_vibrate(0.0f, 0.2f, 20);
        }
        return;
    }
    open = false;
    if (chosen != NONE)
        act(chosen);
}

void wheel_show(void)
{
    RECT area;
    char picture[16];
    GetClientRect(pointer_window(), &area);
    float width = (float)area.right, height = (float)area.bottom, now = (float)(GetTickCount() - opened);
    if (said && GetTickCount() - said < SAID)
        prompts_add_caption(word_of_game("SAVING_GAME", "Saving Game"), width / 2, height * SAID_AT, height * SAID_WIDTH, height * SAID_HEIGHT, true);
    if (!open)
        return;
    float strength = min(now / APPEARS, 1.0f), size = height * SIZE * (0.94f + 0.06f * strength);
    prompts_clear();
    prompts_add_picture("wheel_base", width / 2, height * MIDDLE, size, strength);
    if (chosen == NONE)
        return;
    snprintf(picture, sizeof picture, "wheel_%d", chosen);
    prompts_add_picture(picture, width / 2, height * MIDDLE, size, strength);
    const char *name = entries[chosen].key ? word_of_game(entries[chosen].key, entries[chosen].otherwise) : word(entries[chosen].word);
    prompts_add_caption(name, width / 2, height * MIDDLE, height * NAME_WIDTH, height * NAME_HEIGHT, false);
}
