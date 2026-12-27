#include "settings.h"

#include <SDL3/SDL.h>
#include <string.h>

#define USUAL_SPEED 5

settings_t settings = {.fullscreen = true, .white_buttons = true, .autosave = true, .sharp = true, .edges = EDGES_AUTOMATIC, .camera_speed = USUAL_SPEED, .music = SETTING_STEPS, .effects = SETTING_STEPS};

const char *const settings_looks[LOOKS] = {"automatic", "xbox", "playstation", "switch"};
const char *const settings_languages[SETTING_LANGUAGES] = {"installed", "en", "de", "sv", "no", "fi", "cs", "hu"};

const char *const settings_edges[SETTING_EDGES] = {"off", "2x", "4x", "8x", "automatic"};

typedef struct {
    const char *name;
    bool *flag;
    int *number;
    const char *on, *off;
    const char *const *names;
    int count;
} entry_t;

static const entry_t entries[] = {
    {"controls", &settings.classic, NULL, "original", "modern"},
    {"controls_chosen", &settings.controls_chosen, NULL, "yes", "no"},
    {"camera_speed", NULL, &settings.camera_speed, NULL, NULL},
    {"invert_camera", &settings.invert_camera, NULL, "on", "off"},
    {"fullscreen", &settings.fullscreen, NULL, "on", "off"},
    {"button_pictures", &settings.white_buttons, NULL, "white", "coloured"},
    {"buttons", NULL, &settings.look, NULL, NULL, settings_looks, LOOKS},
    {"language", NULL, &settings.language, NULL, NULL, settings_languages, SETTING_LANGUAGES},
    {"autosave", &settings.autosave, NULL, "on", "off"},
    {"sharp_textures", &settings.sharp, NULL, "on", "off"},
    {"wheel_known", &settings.wheel_known, NULL, "yes", "no"},
    {"smooth_edges", NULL, &settings.edges, NULL, NULL, settings_edges, SETTING_EDGES},
    {"music", NULL, &settings.music, NULL, NULL},
    {"effects", NULL, &settings.effects, NULL, NULL},
};

static int find_name(const entry_t *entry, const char *value)
{
    for (int i = 0; i < entry->count; i++)
        if (!strcmp(entry->names[i], value))
            return i;
    return 0;
}

bool settings_read(const char *name, const char *value)
{
    for (size_t i = 0; i < SDL_arraysize(entries); i++) {
        const entry_t *entry = &entries[i];
        if (strcmp(entry->name, name))
            continue;
        if (entry->flag)
            *entry->flag = !strcmp(value, entry->on);
        else if (entry->names)
            *entry->number = find_name(entry, value);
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
        if (entry->names)
            SDL_strlcpy(number, entry->names[*entry->number], sizeof number);
        line(file, entry->name, entry->flag ? (*entry->flag ? entry->on : entry->off) : number);
    }
}

float settings_camera_factor(void)
{
    return (float)SDL_max(settings.camera_speed, 1) / USUAL_SPEED;
}
