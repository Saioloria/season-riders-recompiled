#ifndef SR_LAUNCHER_SCENE_H
#define SR_LAUNCHER_SCENE_H

#include <SDL3/SDL.h>
#include <stdbool.h>

bool scene_start(void);
void scene_update(float seconds, bool settings, bool calm);
void scene_draw(int width, int height, SDL_FRect area);
void scene_draw_torn(int width, int height, SDL_FRect area);
void scene_draw_front(void);
void scene_leave(void);
void scene_come_back(void);
void scene_hurry(void);
bool scene_gone(void);
float scene_leaving(void);
float scene_away(void);
int scene_strip(SDL_FPoint pointer);
SDL_FColor scene_color(int game);

#endif
