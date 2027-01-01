#include <stdio.h>

#include "engine.h"
#include "engine_info.h"
#include "game_fixes.h"
#include "guest.h"
#include "hooks.h"
#include "log.h"
#include "options.h"
#include "quest_log.h"

#define MESSAGE_ROW 0x2796
#define MESSAGE_CHOSEN 0x2E15
#define THING_ITEM 0x140
#define THING_ITEM_LENGTH 0x150
#define THING_ITEM_ROOM 0x154
#define SHORT_TEXT 0x10
#define ITEM_FLAGS 0x1FC
#define FROM_QUEST 0x10
#define KINDS 16
#define ROW_COLOR 8
#define ROW_CHOSEN 8
#define WINDOWS 3
#define LISTENER 0x3C

static const float gray[4] = {0.75f, 0.75f, 0.75f, 1.0f};

static bool after_loading;

static void answer_for_done(uint32_t quest, uint32_t row)
{
    uint32_t state = MEM32(quest + QUEST_STATE);
    MEM32(quest + QUEST_STATE) = state == STATE_DONE ? STATE_READY : STATE_NONE;
    lifted_quest_message();
    MEM32(quest + QUEST_STATE) = state;
    if (state == STATE_DONE)
        MEM32(row + ROW_COLOR) = guest_keep(gray, sizeof gray);
}

void hook_quest_message(void)
{
    uint32_t quest = g_ecx, message = MEM32(g_esp + 4), data = MEM32(g_esp + 8);
    if (!options.original && quest_log_shows_done() && message == MESSAGE_ROW) {
        answer_for_done(quest, data);
        return;
    }
    bool before = after_loading;
    after_loading = !options.original && message == engine_info.loaded_message;
    if (after_loading)
        game_fixes_loaded();
    lifted_quest_message();
    after_loading = before;
    if (options.original || message != MESSAGE_CHOSEN || !MEM32(data + ROW_CHOSEN))
        return;
    uint32_t result = g_eax;
    quest_log_show(quest);
    g_eax = result;
}

static uint32_t given_item(uint32_t thing)
{
    char path[128];
    uint32_t name = thing + THING_ITEM;
    if (!MEM32(thing + THING_ITEM_LENGTH))
        return 0;
    if (MEM32(thing + THING_ITEM_ROOM) >= SHORT_TEXT)
        name = MEM32(name);
    snprintf(path, sizeof path, "global/%s", (const char *)guest_pointer(name));
    uint32_t item = engine_find(path);
    return item && MEM32(item + ITEM_FLAGS) & FROM_QUEST ? item : 0;
}

void hook_thing_state(void)
{
    static uint32_t told;
    uint32_t thing = g_ecx, state = MEM32(g_esp + 8), item = after_loading && state == STATE_DONE ? given_item(thing) : 0;
    g_ecx = thing;
    if (!item) {
        lifted_thing_state();
        return;
    }
    MEM32(item + ITEM_FLAGS) &= ~FROM_QUEST;
    lifted_thing_state();
    MEM32(item + ITEM_FLAGS) |= FROM_QUEST;
    if (item != told)
        log_line("game fix: a quest keeps the things it gave after loading");
    told = item;
}

void hook_take_item(void)
{
    static uint32_t asked[KINDS];
    static int count;
    if (options.original) {
        lifted_take_item();
        return;
    }
    bool again = count == KINDS;
    for (int i = 0; i < count; i++)
        again |= asked[i] == g_ecx;
    if (again) {
        log_line("game fix: a thing that is not in the bag is not looked for twice");
        g_esp += 4;
        return;
    }
    asked[count++] = g_ecx;
    lifted_take_item();
    count--;
}

void hook_quest_gone(void)
{
    uint32_t quest = g_ecx;
    for (int i = 0; i < WINDOWS && !options.original; i++) {
        uint32_t window = MEM32(engine_info.quest_windows + 4 * i);
        if (window && MEM32(window + LISTENER) == quest) {
            MEM32(window + LISTENER) = 0;
            log_line("game fix: a window lets go of a quest that is removed");
        }
    }
    lifted_quest_gone();
}
