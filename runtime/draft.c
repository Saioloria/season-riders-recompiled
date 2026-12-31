#include "draft.h"

#include <SDL3/SDL.h>
#include <string.h>

#include "controls.h"
#include "display.h"
#include "log.h"
#include "packs.h"
#include "quality.h"
#include "settings.h"

typedef struct {
    int scene[SCENE_LOOKS], quality, resolution, edges, sharpness, rate, hud, filter, filter_strength, rain, effects_lowered;
    bool coarse, looks_off, fullscreen, half_fullscreen, dock_at_edge, old_shape, classic, reshade, vsync, own_effects;
    int graphics;
    char pack[sizeof settings.pack];
} choice_t;

static choice_t in_use, draft, kept;
static bool swapped;

static void take(choice_t *choice)
{
    memset(choice, 0, sizeof *choice);
    memcpy(choice->scene, settings.scene, sizeof choice->scene);
    choice->quality = settings.quality;
    choice->resolution = settings.resolution;
    choice->edges = settings.edges;
    choice->sharpness = settings.sharpness;
    choice->rate = settings.rate;
    choice->hud = settings.hud;
    choice->coarse = settings.coarse;
    choice->looks_off = settings.looks_off;
    choice->fullscreen = settings.fullscreen;
    choice->half_fullscreen = settings.half_fullscreen;
    choice->dock_at_edge = settings.dock_at_edge;
    choice->old_shape = settings.old_shape;
    choice->classic = settings.classic;
    choice->own_effects = settings.own_effects;
    choice->filter = settings.filter;
    choice->filter_strength = settings.filter_strength;
    choice->rain = settings.rain;
    choice->effects_lowered = settings.effects_lowered;
    choice->reshade = settings.reshade;
    choice->vsync = settings.vsync;
    choice->graphics = settings.graphics;
    SDL_strlcpy(choice->pack, settings.pack, sizeof choice->pack);
}

static void give(const choice_t *choice)
{
    memcpy(settings.scene, choice->scene, sizeof settings.scene);
    settings.quality = choice->quality;
    settings.resolution = choice->resolution;
    settings.edges = choice->edges;
    settings.sharpness = choice->sharpness;
    settings.rate = choice->rate;
    settings.hud = choice->hud;
    settings.coarse = choice->coarse;
    settings.looks_off = choice->looks_off;
    settings.fullscreen = choice->fullscreen;
    settings.half_fullscreen = choice->half_fullscreen;
    settings.dock_at_edge = choice->dock_at_edge;
    settings.old_shape = choice->old_shape;
    settings.classic = choice->classic;
    settings.own_effects = choice->own_effects;
    settings.filter = choice->filter;
    settings.filter_strength = choice->filter_strength;
    settings.rain = choice->rain;
    settings.effects_lowered = choice->effects_lowered;
    settings.reshade = choice->reshade;
    settings.vsync = choice->vsync;
    settings.graphics = choice->graphics;
    SDL_strlcpy(settings.pack, choice->pack, sizeof settings.pack);
}

void draft_open(void)
{
    take(&in_use);
    draft = in_use;
}

void draft_show(bool shown)
{
    if (shown == swapped)
        return;
    swapped = shown;
    take(shown ? &kept : &draft);
    give(shown ? &draft : &kept);
}

bool draft_is_changed(void)
{
    choice_t now;
    if (!swapped)
        return memcmp(&draft, &in_use, sizeof draft) != 0;
    take(&now);
    return memcmp(&now, &in_use, sizeof now) != 0;
}

bool draft_follow(void)
{
    choice_t now;
    take(&now);
    if (!memcmp(&now, &in_use, sizeof now))
        return false;
    if (!draft_is_changed())
        draft = now;
    in_use = now;
    return true;
}

void draft_apply(void)
{
    bool other_pack = strcmp(draft.pack, in_use.pack);
    if (draft.quality != in_use.quality)
        settings.lowered = 0;
    give(&draft);
    in_use = draft;
    quality_follow_settings();
    if (other_pack)
        packs_reload();
    display_follow_settings();
    display_picture_changed();
    controls_save();
    log_line("settings: applied, style %d, effects %d, textures %s, quality %d, %s, shape %d", settings_style(), settings_strength(), settings.pack[0] ? settings.pack : "original", settings.quality,
             settings.fullscreen ? "fullscreen" : "window", settings.old_shape);
}

void draft_drop(void)
{
    draft = in_use;
}
