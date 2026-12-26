#ifndef SR_LAUNCHER_ROOM_H
#define SR_LAUNCHER_ROOM_H

#include "scene.h"

typedef enum { ROOM_NOTHING, ROOM_PLAY, ROOM_QUIT } room_action_t;

room_action_t room_draw(scene_wish_t *wish, bool active, float opacity, float seconds);
void room_notice(const char *format, ...);

#endif
