#ifndef SR_DISCORD_H
#define SR_DISCORD_H

#include <stdbool.h>

void discord_start(bool hidden);
void discord_show(const char *details, const char *state);
void discord_frame(void);
const char *discord_game_name(const char *folder);

#endif
