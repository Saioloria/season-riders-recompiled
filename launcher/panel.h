#ifndef SR_LAUNCHER_PANEL_H
#define SR_LAUNCHER_PANEL_H

#include <stdbool.h>

typedef enum { TAB_SAVES, TAB_DISC, TAB_PICTURE, TAB_SOUND, TAB_CONTROLS, TAB_LANGUAGE, TAB_ABOUT, TABS } tab_t;
typedef enum { PANEL_NOTHING, PANEL_PLAY, PANEL_FULLSCREEN, PANEL_QUIT } panel_action_t;

bool panel_start(void);
void panel_open(tab_t tab);
void panel_ask_source(int game);
void panel_ask_quit(void);
void panel_take_source(const char *path);
bool panel_is_open(void);
float panel_shown(void);
int panel_row(void);
panel_action_t panel_draw(float seconds, bool calm);

#endif
