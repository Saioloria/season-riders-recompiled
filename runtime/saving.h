#ifndef SR_SAVING_H
#define SR_SAVING_H

#include <stdbool.h>
#include <stddef.h>

bool saving_possible(void);
bool saving_has_games(void);
bool saving_now(void);
void saving_update(bool in_world);
void saving_keep_before(const char *path);
void saving_was_read(const char *path);
const char *saving_path(const char *path, char *changed, size_t size);

#endif
