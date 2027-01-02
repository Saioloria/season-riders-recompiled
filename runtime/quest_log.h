#ifndef SR_QUEST_LOG_H
#define SR_QUEST_LOG_H

#include <stdbool.h>
#include <stdint.h>

#define QUEST_LOG_SWITCH "QuestLogSwitch"

#define QUEST_STATE 0x74
#define STATE_NONE 0
#define STATE_OFFERED 1
#define STATE_ACTIVE 2
#define STATE_READY 3
#define STATE_DONE 4

void quest_log_update(void);
void quest_log_name(void);
uint32_t quest_log_button(void);
void quest_log_switch(void);
bool quest_log_shows_done(void);
void quest_log_show(uint32_t quest);
void quest_log_report(void);

#endif
