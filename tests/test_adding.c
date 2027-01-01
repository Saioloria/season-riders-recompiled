#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#include "games.h"
#include "mod_list.h"
#include "options.h"
#include "pack_add.h"
#include "reshade_setup.h"

#define ENTRY 0x88

static char root[900];
static int failures;

static void expect(const char *what, bool right)
{
    if (!right)
        failures++, printf("wrong: %s\n", what);
}

static void put_bytes(const char *name, const void *data, size_t size)
{
    char path[1400];
    SDL_snprintf(path, sizeof path, "%s/%s", root, name);
    char *cut = strrchr(path, '/');
    *cut = 0;
    SDL_CreateDirectory(path);
    *cut = '/';
    SDL_SaveFile(path, data, size);
}

static void put(const char *name, const char *text)
{
    put_bytes(name, text, strlen(text));
}

static bool is_there(const char *name)
{
    char path[1400];
    SDL_snprintf(path, sizeof path, "%s/%s", root, name);
    return SDL_GetPathInfo(path, NULL);
}

static void make_game(const char *game, const char *first, const char *second)
{
    Uint8 archive[20 + 2 * ENTRY + 8] = {0};
    char name[200];
    const Uint32 header[5] = {0x4B454547, 256, 0, 0, 2}, place[2] = {20 + 2 * ENTRY, 4};
    memcpy(archive, header, sizeof header);
    for (int i = 0; i < 2; i++) {
        memcpy(archive + 20 + i * ENTRY, place, sizeof place);
        SDL_snprintf((char *)archive + 28 + i * ENTRY, ENTRY - 8, "Data\\%s", i ? second : first);
    }
    SDL_snprintf(name, sizeof name, "orig/%s/data.csa", game);
    put_bytes(name, archive, sizeof archive);
    SDL_snprintf(name, sizeof name, "orig/%s/textures.names", game);
    put(name, "# textures of the disc, 2\n0000000000000001 Barn\t64x64\n0000000000000002 Tree\t64x64\n");
}

static add_report_t add(const char *const *sources, int count, add_state_t wanted)
{
    add_report_t report;
    char paths[4][1400];
    const char *files[4];
    for (int i = 0; i < count; i++) {
        SDL_snprintf(paths[i], sizeof paths[i], "%s/%s", root, sources[i]);
        files[i] = paths[i];
    }
    pack_add_start(files, count, 0);
    for (int i = 0; i < 500 && pack_add_state(&report) == ADD_WORKING; i++)
        SDL_Delay(10);
    expect(sources[0], pack_add_state(&report) == wanted);
    return report;
}

static void test_adding(void)
{
    put("drop/Meadow/Data/Horse.pme", "mesh");
    put_bytes("drop/Meadow/Step.wav", "\0\0\0\0", 4);
    put("drop/Meadow/texts.txt", "A = b");
    put("drop/Meadow/barn.PNG", "picture");
    put("drop/Meadow/cat.png", "picture");
    put("drop/Meadow/readme.txt", "by me");
    put("drop/Meadow/.hidden.pme", "no");
    add_report_t report = add((const char *[]){"drop/Meadow/"}, 1, ADD_DONE);
    expect("files and textures are told apart", report.files == 2 && report.taken == 1 && report.unknown == 1 && report.game == 0 && !strcmp(report.name, "Meadow"));
    expect("the mod is there", is_there("orig/autumn/mods/Meadow/Horse.pme") && is_there("orig/autumn/mods/Meadow/texts.txt") && is_there("orig/autumn/mods/Meadow/readme.txt") && !is_there("orig/autumn/mods/Meadow/.hidden.pme") && !is_there("orig/autumn/mods/Meadow/Step.wav"));
    expect("the pack is there", is_there("orig/autumn/packs/Meadow/barn.PNG") && !is_there("orig/autumn/packs/Meadow/cat.png"));
    report = add((const char *[]){"drop/Meadow"}, 1, ADD_DONE);
    expect("the same name gets a number", !strcmp(report.name, "Meadow 2") && is_there("orig/autumn/mods/Meadow 2/Horse.pme"));
    put("drop/Ice/Lake.pte", "texture");
    report = add((const char *[]){"drop/Ice"}, 1, ADD_DONE);
    expect("a mod goes to the game it fits", report.game == 1 && is_there("orig/winter/mods/Ice/Lake.pte") && !is_there("orig/autumn/mods/Ice") && !is_there("orig/winter/packs/Ice"));
    put("drop/Nothing/House.pme", "mesh");
    put("drop/Nothing/notes.txt", "words");
    add((const char *[]){"drop/Nothing"}, 1, ADD_FOREIGN);
    report = add((const char *[]){"drop/Meadow/Data/Horse.pme", "drop/Meadow/texts.txt"}, 2, ADD_DONE);
    expect("single files work", report.files == 2 && !strcmp(report.name, "Horse + 1"));
    put("drop/Warm.ini", "[General]\nTechniques=CAS@CAS.fx\n");
    put("drop/desktop.ini", "[Icon]");
    report = add((const char *[]){"drop/Warm.ini", "drop/desktop.ini"}, 2, ADD_DONE);
    expect("looks are counted", report.looks == 1 && !report.files);
    expect("nothing is left over", !is_there("orig/autumn/mod.part") && !is_there("orig/autumn/pack.part") && !is_there("orig/winter/mod.part"));
}

static void test_list(void)
{
    int count;
    const mod_t *mods = mod_list(games[0].folder, &count);
    expect("the mods are listed", count == 3 && !strcmp(mods[0].name, "Horse + 1") && !strcmp(mods[1].name, "Meadow") && !strcmp(mods[2].name, "Meadow 2") && mods[2].state == MOD_ON);
    mod_facts_t facts = mod_list_facts(1);
    expect("the lower one covers", facts.files == 2 && facts.covered == 1 && !strcmp(facts.covered_by, "Meadow 2") && !mod_list_facts(2).covered);
    mod_list_move(1, 1);
    expect("moving changes who counts", !strcmp(mods[2].name, "Meadow") && !strcmp(mod_list_facts(1).covered_by, "Meadow") && !mod_list_facts(2).covered);
    mod_list_move(2, 1);
    mod_list_switch(2);
    expect("what is off covers nothing", mods[2].state == MOD_OFF && !mod_list_facts(1).covered && mod_list_facts(0).covered == 1);
    mod_list_forget();
    mods = mod_list(games[0].folder, &count);
    expect("the order stays", count == 3 && !strcmp(mods[2].name, "Meadow") && mods[2].state == MOD_OFF && mods[0].state == MOD_ON);
    put("orig/autumn/mods/order.txt", "broken Meadow\n");
    expect("a mod is blamed", mod_list_blames(games[0].folder, 1) && !mod_list_blames(games[0].folder, SDL_MAX_TIME));
}

static void test_unloading(void)
{
    expect("a game is unloaded", games_unload(0));
    make_game("autumn", "Horse.pme", "Step.wav");
    put("orig/autumn/mods/Newer/a.pte", "newer");
    games_refresh();
    games_forget_unloaded(0);
    expect("mods and packs stay when the disc is read again", !games_was_unloaded(0) && is_there("orig/autumn/mods/Meadow/Horse.pme") && is_there("orig/autumn/mods/Newer/a.pte") && is_there("orig/autumn/packs/Meadow/barn.PNG"));
}

static void test_looks(void)
{
    char names[RESHADE_LOOKS][RESHADE_LOOK];
    int chosen;
    put("user/ReShade/ReShade.ini", "[GENERAL]\r\nPresetPath=.\\Presets\\1 Clear.ini\r\n\r\n[INPUT]\r\nKeyNextPreset=120,0,0,0\r\n");
    put("user/ReShade/Presets/1 Clear.ini", "Techniques=\n");
    expect("a look is added", reshade_setup_add("Warm.ini", "Techniques=", 11) && is_there("user/ReShade/Presets/Warm.ini"));
    expect("an effect is added", reshade_setup_add("Sun.fx", "code", 4) && is_there("user/ReShade/Shaders/Sun.fx"));
    expect("the looks are listed", reshade_setup_looks(names, &chosen) == 2 && chosen == 0 && !strcmp(names[1], "Warm.ini"));
    expect("a look is chosen", reshade_setup_choose("Warm.ini") && reshade_setup_looks(names, &chosen) == 2 && chosen == 1);
    char path[1400], *text;
    SDL_snprintf(path, sizeof path, "%s/user/ReShade/ReShade.ini", root);
    text = SDL_LoadFile(path, NULL);
    expect("the rest stays", text && !strcmp(text, "[GENERAL]\r\nPresetPath=.\\Presets\\Warm.ini\r\n\r\n[INPUT]\r\nKeyNextPreset=120,0,0,0\r\n"));
    SDL_free(text);
}

int main(int argc, char **argv)
{
    SDL_snprintf(root, sizeof root, "%s/project-%u", argc > 1 ? argv[1] : "test-adding", (unsigned)SDL_GetPerformanceCounter());
    SDL_snprintf(options.user, sizeof options.user, "%s/user", root);
    put("config/autumn.json", "{\"engine\": \"engine-2007-12\"}");
    put("config/winter.json", "{\"engine\": \"engine-2008-06\"}");
    put("runtime/code_part.c", "");
    make_game("autumn", "Horse.pme", "Step.wav");
    make_game("winter", "Lake.pte", "Step.wav");
    expect("the project folder is found", games_find_root(root));
    games_refresh();
    expect("the games are there", games[0].state != GAME_MISSING && games[1].state != GAME_MISSING);
    test_adding();
    test_list();
    test_unloading();
    test_looks();
    pack_add_stop();
    printf("%d failures\n", failures);
    return failures != 0;
}
