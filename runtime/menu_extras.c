#include "menu_extras.h"

#include <stdbool.h>
#include <string.h>
#include <windows.h>

#include "bar.h"
#include "shortcuts.h"
#include "engine.h"
#include "engine_info.h"
#include "film.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "quest_log.h"
#include "settings_menu.h"
#include "view.h"

#define INTERVAL 500
#define SETTLED 1000
#define SAVE "/Mission.SaveHack();"
#define SAVE_BUTTON_LEFT 20.0f
#define SAVE_BUTTON_WIDTH 170.0f

typedef struct {
    const char *dialog, *yes, *pattern, *name, *command;
} question_t;

static const question_t questions[] = {
    {"QuitGameYesNoDialog", "YestButton", "global/SaveDialog/SaveAndQuitButton", "SaveAndQuit", "recomp save_and_quit"},
    {"NewGameYesNoDialog", "YestButton", "global/SaveDialog/SaveAndContinue", "SaveAndNew", "recomp save_and_new"},
};

static void add_save_button(const question_t *question, uint32_t dialog)
{
    uint32_t yes = view_find(dialog, question->yes), pattern = engine_find(question->pattern);
    if (!yes || !pattern)
        return;
    uint32_t button = engine_copy(pattern, dialog);
    if (!button)
        return;
    rect_t place = view_local_rect(yes);
    engine_set_name(button, question->name);
    engine_set_click(button, question->command);
    view_place_part(button, SAVE_BUTTON_LEFT, place.y, SAVE_BUTTON_WIDTH, place.height);
    engine_set_active(button, true);
    log_line("%s: button for saving added", question->dialog);
}

void menu_extras_update(bool in_world)
{
    static DWORD last, world_since;
    if (!in_world)
        world_since = 0;
    else if (!world_since)
        world_since = film_ticks();
    if (!world_since || film_ticks() - world_since < SETTLED)
        return;
    if (options.original || film_ticks() - last < INTERVAL || !engine_info.engine_object)
        return;
    last = film_ticks();
    quest_log_update();
    uint32_t menu = view_find(MEM32(engine_info.engine_object), "MainMenu");
    for (size_t i = 0; menu && i < ARRAYSIZE(questions); i++) {
        uint32_t dialog = view_find(menu, questions[i].dialog);
        if (dialog && !view_find(dialog, questions[i].name))
            add_save_button(&questions[i], dialog);
    }
}

static void save_and_answer(uint32_t button)
{
    uint32_t dialog = view_parent(button), yes = view_find(dialog, "YestButton");
    engine_run_script(button, SAVE);
    if (yes)
        engine_click(yes);
}

void menu_extras_command(uint32_t object, const char *command)
{
    if (!strcmp(command, "quests"))
        quest_log_switch();
    else if (!strcmp(command, "bar"))
        bar_turn();
    else if (!strcmp(command, "mood"))
        shortcuts_turn_mood();
    else if (!strncmp(command, "settings ", 9))
        settings_menu_command(command + 9);
    else if (!strcmp(command, "save_and_quit") || !strcmp(command, "save_and_new"))
        save_and_answer(object);
}
