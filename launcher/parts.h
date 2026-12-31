#ifndef SR_LAUNCHER_PARTS_H
#define SR_LAUNCHER_PARTS_H

#include "draw.h"

#define PICTURE_SOLID 0.74f
#define PICTURE_BEHIND(size) ((size) * PICTURE_SOLID * (0.5f + GAP_INSIDE))
#define SLIDE 7.0f

typedef enum {
    ICON_GENERAL, ICON_PICTURE, ICON_SOUND, ICON_CONTROLS, ICON_MODS, ICON_EXTRAS, ICON_ABOUT, ICON_DISC, ICON_PLAY,
    ICON_SAVES, ICON_SETTINGS, ICON_QUIT, ICON_DOWNLOAD, ICON_FOLDER, ICON_PLUS, ICON_LOOKS, ICON_TICK, ICONS
} icon_t;

extern const SDL_FColor parts_white, parts_text, parts_quiet;

bool parts_start(void);
void parts_stroke(SDL_FColor color);
float parts_baseline(float top, float line, float size);
void parts_mark(float x, float y, float width, float height, float amount, float opacity);
void parts_icon(icon_t icon, float x, float y, float size, float opacity);
void parts_arrow(float x, float y, bool right, float opacity);
void parts_knob(float x, float y);
void parts_logo(SDL_FRect area);
void parts_prompt(const char *key, const char *button, float x, float y, float size);
bool parts_entry(int id, SDL_FPoint at, float width, float size, float line, const char *text, const char *note);
bool parts_back(int id, SDL_FPoint at, float width, float size, float line);
float parts_hint_width(const char *const keys[2], const char *const buttons[2], const char *text);
float parts_hint(float x, float y, const char *const keys[2], const char *const buttons[2], const char *text);

#endif
