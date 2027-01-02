#include "quest_log.h"

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stdint.h>

#include "engine.h"
#include "engine_info.h"
#include "focus.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "view.h"
#include "words.h"

#define WINDOW "global/QuestWindow"
#define QUESTS "global/Quests"
#define CLASS_QUEST 0x7B
#define PATTERN "global/SaveDialog/SaveAndContinue"
#define BUTTON_LEFT 34.0f
#define BUTTON_TOP (-27.0f)
#define BUTTON_WIDTH 146.0f

#define LONGEST 4096
#define MOST_QUESTS 512

static bool shows_done;

static void add_text(char *text, const char *quest, const char *part)
{
    static char found[LONGEST];
    char key[96];
    SDL_snprintf(key, sizeof key, "%s%s", quest, part);
    if (!words_find(key, found, sizeof found) || !found[0])
        return;
    if (text[0])
        SDL_strlcat(text, "\n\n", LONGEST);
    SDL_strlcat(text, found, LONGEST);
}

void quest_log_show(uint32_t quest)
{
    static char text[LONGEST];
    uint32_t view = engine_info.quest_text ? MEM32(engine_info.quest_text) : 0;
    bool done = MEM32(quest + QUEST_STATE) == STATE_DONE;
    if (!view)
        return;
    text[0] = 0;
    add_text(text, view_name(quest), done ? "_Giver" : "_Text");
    add_text(text, view_name(quest), done ? "_Complete" : "_Giver");
    if (!text[0])
        return;
    engine_fill_text(text, sizeof text);
    engine_set_text(view, text);
}

bool quest_log_shows_done(void)
{
    return shows_done;
}

static void set_label(uint32_t button)
{
    engine_set_text(button, word(shows_done ? WORD_QUESTS_DONE : WORD_QUESTS_NOW));
}

static uint32_t find_list(uint32_t window)
{
    for (uint32_t i = 0; i < view_child_count(window); i++) {
        uint32_t child = view_child(window, i);
        if (child && view_class(child) == CLASS_TABLE_VIEW)
            return child;
        uint32_t found = child ? find_list(child) : 0;
        if (found)
            return found;
    }
    return 0;
}

static void explain_empty(uint32_t window)
{
    uint32_t view = engine_info.quest_text ? MEM32(engine_info.quest_text) : 0, list = view && view_is_started(window) ? find_list(window) : 0;
    if (list && !view_text_length(view) && !focus_count_rows(list))
        engine_set_text(view, word(WORD_NO_QUESTS));
}

void quest_log_update(void)
{
    uint32_t window = engine_find(WINDOW), pattern = window ? engine_find(PATTERN) : 0;
    if (window)
        explain_empty(window);
    if (shows_done && !quest_log_button())
        quest_log_switch();
    if (!pattern || view_find(window, QUEST_LOG_SWITCH))
        return;
    uint32_t button = engine_copy(pattern, window);
    if (!button)
        return;
    shows_done = false;
    engine_set_name(button, QUEST_LOG_SWITCH);
    engine_set_click(button, "recomp quests");
    set_label(button);
    view_place_part(button, BUTTON_LEFT, BUTTON_TOP, BUTTON_WIDTH, view_local_rect(pattern).height);
    engine_set_active(button, true);
    log_line("quest log: switch added");
}

void quest_log_name(void)
{
    uint32_t window = engine_find(WINDOW), button = window ? view_find(window, QUEST_LOG_SWITCH) : 0;
    if (button)
        set_label(button);
}

uint32_t quest_log_button(void)
{
    uint32_t window = engine_find(WINDOW);
    return window && view_active(window) && view_visible(window) ? view_find(window, QUEST_LOG_SWITCH) : 0;
}

static bool is_listed(uint32_t quest)
{
    uint32_t state = MEM32(quest + QUEST_STATE);
    return shows_done ? state == STATE_DONE : state == STATE_ACTIVE || state == STATE_READY;
}

static uint32_t first_listed(uint32_t object)
{
    uint32_t found = object && view_class(object) == CLASS_QUEST && is_listed(object) ? object : 0;
    for (uint32_t i = 0; object && !found && i < view_child_count(object); i++)
        found = first_listed(view_child(object, i));
    return found;
}

void quest_log_switch(void)
{
    uint32_t window = engine_find(WINDOW), button = window ? view_find(window, QUEST_LOG_SWITCH) : 0;
    if (!button)
        return;
    shows_done = !shows_done;
    set_label(button);
    uint32_t quest = first_listed(engine_find(QUESTS));
    if (quest)
        quest_log_show(quest);
    else if (engine_info.quest_text && MEM32(engine_info.quest_text))
        engine_set_text(MEM32(engine_info.quest_text), "");
}

static void report(uint32_t object, uint32_t states[MOST_QUESTS], int *number)
{
    if (object && view_class(object) == CLASS_QUEST && *number < MOST_QUESTS) {
        uint32_t state = MEM32(object + QUEST_STATE), *last = &states[(*number)++];
        if (state != *last)
            log_line("quest: %s is now %u, it was %u", view_name(object), state, *last);
        *last = state;
    }
    for (uint32_t i = 0; object && i < view_child_count(object); i++)
        report(view_child(object, i), states, number);
}

void quest_log_report(void)
{
    static uint32_t states[MOST_QUESTS];
    int number = 0;
    report(engine_find(QUESTS), states, &number);
    log_line("quest: %d looked at, chosen is %s", number, focus_chosen());
}
