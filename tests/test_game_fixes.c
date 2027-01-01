#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "engine.h"
#include "engine_info.h"
#include "film.h"
#include "game_fixes.h"
#include "log.h"
#include "options.h"
#include "start.h"
#include "view.h"
#include "win32hle.h"

#define POINTS 0xE0

options_t options;
const engine_info_t engine_info = {0};
const recomp_dispatch_entry_t recomp_dispatch_table[] = {{0}};
const uint32_t recomp_dispatch_count = 0;

static const char *const names[] = {"global/E1_Quest_L00_029", "global/E1_Quest_L00_030", "global/E1_Quest_L00_031",
                                    "global/E1_Quest_L00_032"};
static uint32_t *quests[4];
static int failures;

uint32_t film_ticks(void)
{
    return GetTickCount();
}

uint32_t engine_find(const char *path)
{
    for (int i = 0; i < 4; i++)
        if (!strcmp(path, names[i]))
            return hle_va(quests[i]);
    return 0;
}

bool start_in_game(void)
{
    return false;
}

bool view_active(uint32_t object)
{
    return object != 0;
}

bool view_visible(uint32_t object)
{
    return object != 0;
}

void engine_run_script(uint32_t object, const char *script)
{
    (void)object;
    (void)script;
}

void log_line(const char *format, ...)
{
    (void)format;
}

static void expect(const char *what, bool good)
{
    if (good)
        return;
    printf("%s\n", what);
    failures++;
}

static void fill(uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    const uint32_t points[4] = {a, b, c, d};
    for (int i = 0; i < 4; i++)
        quests[i][POINTS / 4] = points[i];
}

static bool has(uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    return quests[0][POINTS / 4] == a && quests[1][POINTS / 4] == b && quests[2][POINTS / 4] == c &&
           quests[3][POINTS / 4] == d;
}

int main(void)
{
    static const char other[] = "global/Horse.Start();";
    static const char race[] = "a(\"E3_Quest_L06_010_Name\"); global/E3_Race_05/RaceID.SetDataInt(3); b();";
    int shorter = 0;

    for (int i = 0; i < 4; i++)
        quests[i] = hle_heap_alloc(512, 1);
    options.original = true;
    fill(0, 100, 150, 200);
    game_fixes_update();
    expect("the original keeps its points", has(0, 100, 150, 200));
    expect("the original keeps its script", game_fixes_script(race) == race);
    expect("the original keeps its path", !game_fixes_path("parent/ScoreCondition", &shorter));

    options.original = false;
    expect("another script stays", game_fixes_script(other) == other);
    expect("the training gets its number",
           !strcmp(game_fixes_script(race), "a(\"E3_Quest_L06_010_Name\"); global/E3_Race_05/RaceID.SetDataInt(4); b();"));

    const char *spare = game_fixes_path("parent/ScoreCondition.GetDataInt() ", &shorter);
    expect("a race without a limit gets the spare one",
           spare && !strcmp(spare, "global/E4_Race_XX/ScoreCondition.GetDataInt() "));
    expect("the difference in length is told",
           shorter == (int)strlen("global/E4_Race_XX/ScoreCondition") - (int)strlen("parent/ScoreCondition"));
    expect("another path stays", !game_fixes_path("global/Horse", &shorter));

    fill(0, 100, 150, 201);
    game_fixes_update();
    expect("unknown points stay", has(0, 100, 150, 201));
    fill(0, 100, 150, 200);
    Sleep(600);
    game_fixes_update();
    expect("the medals get their points", has(100, 150, 200, 0));
    return failures != 0;
}
