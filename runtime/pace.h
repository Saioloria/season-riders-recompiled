#ifndef SR_PACE_H
#define SR_PACE_H

#include <stdbool.h>
#include <windows.h>

UINT pace_interval(void);
void pace_wait(void);
float pace_goal(void);
float pace_rate(void);
int pace_calm(void);
void pace_test_battery(bool on_battery);

#endif
