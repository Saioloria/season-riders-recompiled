#include "guest.h"
#include "hooks.h"
#include "options.h"
#include "quest_log.h"

#define MESSAGE_ROW 0x2796
#define MESSAGE_CHOSEN 0x2E15
#define ROW_COLOR 8
#define ROW_CHOSEN 8

static const float gray[4] = {0.75f, 0.75f, 0.75f, 1.0f};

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
    lifted_quest_message();
    if (options.original || message != MESSAGE_CHOSEN || !MEM32(data + ROW_CHOSEN))
        return;
    uint32_t result = g_eax;
    quest_log_show(quest);
    g_eax = result;
}
