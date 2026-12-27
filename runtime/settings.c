#include "settings.h"

#include <SDL3/SDL.h>
#include <string.h>

#define USUAL_SPEED 5

settings_t settings = {.fullscreen = true, .white_buttons = true, .camera_speed = USUAL_SPEED, .music = SETTING_STEPS, .effects = SETTING_STEPS};

typedef struct {
    const char *name;
    bool *flag;
    int *number;
    const char *on, *off;
} entry_t;

static const entry_t entries[] = {
    {"controls", &settings.classic, NULL, "original", "modern"},
    {"controls_chosen", &settings.controls_chosen, NULL, "yes", "no"},
    {"camera_speed", NULL, &settings.camera_speed, NULL, NULL},
    {"invert_camera", &settings.invert_camera, NULL, "on", "off"},
    {"fullscreen", &settings.fullscreen, NULL, "on", "off"},
    {"button_pictures", &settings.white_buttons, NULL, "white", "coloured"},
    {"music", NULL, &settings.music, NULL, NULL},
    {"effects", NULL, &settings.effects, NULL, NULL},
};

bool settings_read(const char *name, const char *value)
{
    for (size_t i = 0; i < SDL_arraysize(entries); i++) {
        const entry_t *entry = &entries[i];
        if (strcmp(entry->name, name))
            continue;
        if (entry->flag)
            *entry->flag = !strcmp(value, entry->on);
        else
            *entry->number = SDL_clamp(SDL_atoi(value), 0, SETTING_STEPS);
        return true;
    }
    return false;
}

void settings_write(void (*line)(void *file, const char *name, const char *value), void *file)
{
    for (size_t i = 0; i < SDL_arraysize(entries); i++) {
        const entry_t *entry = &entries[i];
        char number[16];
        if (entry->number)
            SDL_snprintf(number, sizeof number, "%d", *entry->number);
        line(file, entry->name, entry->flag ? (*entry->flag ? entry->on : entry->off) : number);
    }
}

float settings_camera_factor(void)
{
    return (float)SDL_max(settings.camera_speed, 1) / USUAL_SPEED;
}
