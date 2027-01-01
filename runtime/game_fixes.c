#include "game_fixes.h"

#include <stdbool.h>
#include <string.h>
#include <windows.h>

#include "engine.h"
#include "engine_info.h"
#include "film.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "start.h"
#include "view.h"

#define LONGEST 8192
#define CHANGES 3
#define FIELDS 4
#define QUEST_POINTS 0xE0
#define QUEST_SKILL 0xF4
#define FIVE 0x40A00000u
#define EVERY_MS 500
#define SPARE_LIMIT "global/E4_Race_XX/ScoreCondition"

typedef struct {
    const char *wrong, *right;
} change_t;

typedef struct {
    const char *name, *marks[2];
    change_t changes[CHANGES];
} fix_t;

typedef struct {
    const char *name;
    struct {
        const char *quest;
        uint32_t offset, wrong, right;
    } fields[FIELDS];
} reward_t;

typedef struct {
    const char *name, *only, *sign;
    bool there;
    const char *script;
} place_t;

static const fix_t fixes[] = {
    {"Autumn, steeplechase training starts its own course",
     {"L00_GeneralRiding_2", "L00_Event_Jumping_2b/RaceID"},
     {{"L00_GeneralRiding_2", "L00_Event_Jumping_2b"}}},
    {"Autumn, Firgrove Cross-Country sets its number",
     {"E1_Quest_L09_004_Name", "L00_Event_Jumping_3RaceID"},
     {{"L00_Event_Jumping_3RaceID", "L00_Event_Jumping_3/RaceID"}}},
    {"Spring, Beauvista dressage gives silver, gold and the training",
     {"E3_Race_06_Medal_Silver", "E3_Quest_L03_008"},
     {{"E3_Quest_L03_008", "E3_Quest_L08_008"},
      {"E3_Quest_L03_009", "E3_Quest_L08_009"},
      {"E3_Quest_L03_010", "E3_Quest_L08_010"}}},
    {"Spring, Beauvista race training counts as training",
     {"E3_Quest_L06_010_Name", "E3_Race_05/RaceID.SetDataInt(3)"},
     {{"E3_Race_05/RaceID.SetDataInt(3)", "E3_Race_05/RaceID.SetDataInt(4)"}}},
    {"Spring, first dressage for silver has its own headline",
     {"E3_Quest_L01_009_Name", "E3_Race_01_Dressage/RaceID.SetDataInt(2)"},
     {{"E3_Quest_L01_009_Name", "E3_Quest_L01_010_Name"}}},
    {"Summer, show jumping has its tutorial",
     {"Tutorial_WesternPleasure", ""},
     {{"Tutorial_WesternPleasure", "Tutorial_ShowJump"}}},
};

static const char *const limits[] = {
    "global/E4_Race_03/ErrorCondition", "global/E4_Race_05/ScoreCondition", "global/E4_Race_06/ScoreCondition",
    "global/E4_Race_09_B/ScoreCondition", "parent/ErrorCondition", "parent/ScoreCondition",
    "parent/parent/ScoreCondition",
};

static const reward_t rewards[] = {
    {"Autumn, steeplechase medals give their points",
     {{"global/E1_Quest_L00_021", QUEST_POINTS, 0, 125},
      {"global/E1_Quest_L00_022", QUEST_POINTS, 125, 250},
      {"global/E1_Quest_L00_023", QUEST_POINTS, 250, 375},
      {"global/E1_Quest_L00_024", QUEST_POINTS, 375, 0}}},
    {"Autumn, lighthouse race medals give their points",
     {{"global/E1_Quest_L00_029", QUEST_POINTS, 0, 100},
      {"global/E1_Quest_L00_030", QUEST_POINTS, 100, 150},
      {"global/E1_Quest_L00_031", QUEST_POINTS, 150, 200},
      {"global/E1_Quest_L00_032", QUEST_POINTS, 200, 0}}},
    {"Summer, Castle Bay Pole Bending training trains the horse",
     {{"global/E4_Quest_L08_011", QUEST_SKILL, 0, FIVE}}},
};

#define IN_SCOTLAND "if( global/InScotland.GetDataInt() == 1 ) { "
#define MAP_OF_SCOTLAND \
    "global/MapWindow/TerrainMapView.SetViewBackground(\"E1_Scotland_Map\"); " \
    "global/GameUI/MapView/TerrainMapView.SetViewBackground(\"E1_Scotland_Map\"); " \
    "global/GlobalTimer.Stop(); }"

static const place_t places[] = {
    {"Autumn, Scotland has its sky, its rain and its map after loading", "global/E1_Quest_L01_001", "global/Sky_Jorvik", false,
     IN_SCOTLAND "global/Sky_Jorvik.SetActive(0); global/Sky.SetActive(1); global/ViewportEffect.SetEnableRainEffect(1); "
                 "global/ViewportEffect.SetViewportEffectGrassMaterial(\"Grass_Detail_Scotland\"); " MAP_OF_SCOTLAND},
    {"Winter, Mr. Sands is in the castle after loading", "global/E2_Quest_L01_001", "global/MrSands_2", true,
     IN_SCOTLAND "global/MrSands_2.Start(); " MAP_OF_SCOTLAND},
};

static bool loaded;

static bool change(char *text, const change_t *change)
{
    char *place = strstr(text, change->wrong);
    size_t old = strlen(change->wrong), new = strlen(change->right), rest = place ? strlen(place + old) + 1 : 0;
    if (!place || (size_t)(place - text) + new + rest > LONGEST)
        return false;
    memmove(place + new, place + old, rest);
    memcpy(place, change->right, new);
    return true;
}

const char *game_fixes_script(const char *script)
{
    static char text[LONGEST];
    if (options.original || !script)
        return script;
    for (size_t i = 0; i < sizeof fixes / sizeof *fixes; i++) {
        const fix_t *fix = &fixes[i];
        if (!strstr(script, fix->marks[0]) || !strstr(script, fix->marks[1]) || strlen(script) >= LONGEST)
            continue;
        strcpy_s(text, sizeof text, script);
        for (int k = 0; k < CHANGES && fix->changes[k].wrong; k++)
            if (!change(text, &fix->changes[k]))
                return script;
        log_line("game fix: %s", fix->name);
        return text;
    }
    return script;
}

const char *game_fixes_path(const char *path, int *shorter)
{
    static char text[LONGEST];
    if (options.original || !path)
        return NULL;
    for (size_t i = 0; i < sizeof limits / sizeof *limits; i++) {
        size_t length = strlen(limits[i]);
        if (strncmp(path, limits[i], length) || strlen(path) >= LONGEST - sizeof SPARE_LIMIT)
            continue;
        strcpy_s(text, sizeof text, SPARE_LIMIT);
        strcat_s(text, sizeof text, path + length);
        *shorter = (int)strlen(SPARE_LIMIT) - (int)length;
        return text;
    }
    return NULL;
}

static void correct(const reward_t *reward)
{
    uint32_t quests[FIELDS] = {0};
    for (int k = 0; k < FIELDS && reward->fields[k].quest; k++) {
        quests[k] = engine_find(reward->fields[k].quest);
        if (!quests[k] || MEM32(quests[k] + reward->fields[k].offset) != reward->fields[k].wrong)
            return;
    }
    for (int k = 0; k < FIELDS && reward->fields[k].quest; k++)
        MEM32(quests[k] + reward->fields[k].offset) = reward->fields[k].right;
    log_line("game fix: %s", reward->name);
}

void game_fixes_loaded(void)
{
    loaded = true;
}

static bool is_there(const char *path)
{
    uint32_t object = engine_find(path);
    return object && view_active(object) && view_visible(object);
}

static void restore_places(void)
{
    uint32_t root = MEM32(engine_info.engine_object);
    loaded = false;
    for (size_t i = 0; i < sizeof places / sizeof *places; i++) {
        if (!engine_find(places[i].only) || !engine_find(places[i].sign) || is_there(places[i].sign) == places[i].there)
            continue;
        engine_run_script(root, places[i].script);
        if (is_there(places[i].sign) == places[i].there)
            log_line("game fix: %s", places[i].name);
    }
}

void game_fixes_update(void)
{
    static ULONGLONG next;
    ULONGLONG now = film_ticks();
    if (options.original || now < next)
        return;
    next = now + EVERY_MS;
    if (loaded && start_in_game())
        restore_places();
    for (size_t i = 0; i < sizeof rewards / sizeof *rewards; i++)
        correct(&rewards[i]);
}
