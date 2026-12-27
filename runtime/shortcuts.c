#include "shortcuts.h"

#include <string.h>

#include "engine.h"
#include "engine_info.h"
#include "focus.h"
#include "native32.h"
#include "options.h"
#include "saving.h"
#include "view.h"
#include "wheel.h"

static const char *const buttons[SHORTCUTS] = {"InventoryButton", "CharacterSheetButton", "HorseSheetButton", "QuestButton", "MedalButton", "HelptButton", NULL};

void shortcuts_update(const bool pressed[SHORTCUTS], bool in_world)
{
    static bool was[SHORTCUTS];
    bool possible = in_world && !options.original && !MEM32(engine_info.modal_window) && !focus_fills_screen();
    for (int i = 0; i < SHORTCUTS; i++) {
        if (!pressed[i] || was[i] || !possible)
            continue;
        uint32_t button = buttons[i] ? view_find(MEM32(engine_info.engine_object), buttons[i]) : 0;
        if (button)
            engine_click(button);
        else if (!buttons[i] && saving_now())
            wheel_say_saved();
    }
    memcpy(was, pressed, sizeof was);
}
