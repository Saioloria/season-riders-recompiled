#ifndef SR_LAUNCHER_TRIAL_PAGE_H
#define SR_LAUNCHER_TRIAL_PAGE_H

#include <SDL3/SDL.h>
#include <stdbool.h>

bool trial_page_is_open(void);
bool trial_page_measures(void);
bool trial_page_can_measure(void);
bool trial_page_can_show(void);
void trial_page_measure(void);
void trial_page_show(void);
void trial_page_test(void);
void trial_page_update(SDL_Window *window, bool calm);
void trial_page_draw(float seconds);

#endif
