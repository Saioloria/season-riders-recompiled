#include "shortcuts.h"

#include <string.h>

#include "effects.h"
#include "engine.h"
#include "engine_info.h"
#include "hud.h"
#include "focus.h"
#include "native32.h"
#include "notice.h"
#include "options.h"
#include "saving.h"
#include "packs.h"
#include "pad_state.h"
#include "pages.h"
#include "photo.h"
#include "quality.h"
#include "settings.h"
#include "view.h"

static const char *const buttons[SHORTCUTS] = {"InventoryButton", "CharacterSheetButton", "HorseSheetButton", "QuestButton", "MedalButton", "HelptButton"};

enum { SAVE = 6, TEXTURES, RELOAD, OLD_PICTURE, FRAME_RATE, NEXT_FILTER, PHOTO };

static void next_filter(void)
{
    if (!effects_possible())
        return;
    settings.filter = (settings.filter + 1) % FILTERS;
    notice_filter();
    controls_save();
}

static void change_picture(int what)
{
    if (what == TEXTURES) {
        packs_turn(1);
        notice_textures();
        controls_save();
    } else if (what == RELOAD) {
        packs_reload();
        notice_reload();
    } else if (what == OLD_PICTURE) {
        quality_next_edition();
        notice_picture();
    } else if (what == NEXT_FILTER) {
        next_filter();
    } else {
        hud_next();
    }
}

void shortcuts_update(const bool pressed[SHORTCUTS], bool in_world)
{
    static bool was[SHORTCUTS];
    bool possible = in_world && !options.original && !MEM32(engine_info.modal_window) && !focus_fills_screen();
    for (int i = 0; i < SHORTCUTS; i++) {
        if (!pressed[i] || was[i] || options.original)
            continue;
        if (i == PHOTO)
            photo_ask(possible && !pages_any_window());
        else if (i >= TEXTURES)
            change_picture(i);
        if (i == SAVE && in_world)
            notice_saved(possible && saving_now());
        if (i < SAVE && in_world && pad_state.in_use && !MEM32(engine_info.modal_window) && (possible || pages_open()) && pages_change_to(buttons[i]))
            continue;
        if (i >= TEXTURES || i == SAVE || !possible)
            continue;
        uint32_t button = buttons[i] ? view_find(MEM32(engine_info.engine_object), buttons[i]) : 0;
        if (button)
            engine_click(button);
    }
    memcpy(was, pressed, sizeof was);
}
