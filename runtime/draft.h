#ifndef SR_DRAFT_H
#define SR_DRAFT_H

#include <stdbool.h>

void draft_open(void);
void draft_show(bool shown);
bool draft_is_changed(void);
bool draft_follow(void);
void draft_apply(void);
void draft_drop(void);

#endif
