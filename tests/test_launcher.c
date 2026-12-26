#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#include "games.h"
#include "options.h"
#include "phrases.h"
#include "places.h"
#include "preferences.h"
#include "ui.h"
#include "work.h"

static int failures;

static void expect(const char *what, bool right)
{
    if (right)
        return;
    printf("wrong: %s\n", what);
    failures++;
}

static void write(const char *folder, const char *name, const char *text)
{
    char path[1024];
    SDL_snprintf(path, sizeof path, "%s\\%s", folder, name);
    char *cut = strrchr(path, '\\');
    *cut = 0;
    SDL_CreateDirectory(path);
    *cut = '\\';
    SDL_SaveFile(path, text, strlen(text));
}

static int count_marks(const char *text, char kind)
{
    int count = 0;
    for (const char *c = text; (c = strchr(c, '%')) != NULL; c += c[1] == '%' ? 2 : 1)
        count += c[1] == kind;
    return count;
}

static void test_phrases(void)
{
    for (int i = 0; i < PHRASES; i++) {
        phrases_speech = SPEECH_GERMAN;
        const char *german = phrase((phrase_t)i);
        phrases_speech = SPEECH_ENGLISH;
        const char *english = phrase((phrase_t)i);
        char what[48];
        SDL_snprintf(what, sizeof what, "phrase %d fits in both languages", i);
        expect(what, german && english && *german && *english && count_marks(german, 's') == count_marks(english, 's') &&
                         count_marks(german, 'd') == count_marks(english, 'd') && !strstr(german, "\xE2\x80\x94") && !strstr(english, "\xE2\x80\x94"));
    }
}

static void test_places(void)
{
    for (int i = 0; i < PLACES; i++)
        for (int k = 0; k < i; k++)
            expect("no two labels overlap", !SDL_HasRectIntersectionFloat(&places[i].plate, &places[k].plate));
}

static int walk_from(int place, int x, int y)
{
    input = (input_t){.device = DEVICE_KEYBOARD};
    ui_focus(LAYER_ROOM, place + 1);
    for (int frame = 0; frame < 2; frame++) {
        ui_begin(LAYER_ROOM, 0.016f);
        input.x = frame ? 0 : x;
        input.y = frame ? 0 : y;
        for (int i = 0; i < PLACES; i++) {
            SDL_FRect area;
            SDL_GetRectUnionFloat(&places[i].thing, &places[i].plate, &area);
            ui_button(i + 1, area);
        }
        ui_end();
    }
    return ui_focused() - 1;
}

static void test_walking(void)
{
    static const int ways[4][2] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};
    bool reached[PLACES] = {[PLACE_SIGN] = true};
    char what[64];
    for (int round = 0; round < PLACES; round++)
        for (int i = 0; i < PLACES; i++)
            for (int k = 0; k < 4 && reached[i]; k++)
                reached[walk_from(i, ways[k][0], ways[k][1])] = true;
    for (int i = 0; i < PLACES; i++) {
        SDL_snprintf(what, sizeof what, "place %d is reached with the arrow keys", i);
        expect(what, reached[i]);
    }
    expect("right of the first game is the second", walk_from(PLACE_GAME, 1, 0) == PLACE_GAME + 1);
    expect("left of the saves is the sound", walk_from(PLACE_SAVES, -1, 0) == PLACE_SOUND);
    expect("below the sign is the disc", walk_from(PLACE_SIGN, 0, 1) == PLACE_DISC);
    expect("above the controls is the way out", walk_from(PLACE_CONTROLS, 0, -1) == PLACE_QUIT);
}

static void test_preferences(void)
{
    preferences = (preferences_t){.size = 2, .game = 3, .original = true, .lamp = false, .fullscreen = true};
    phrases_speech = SPEECH_ENGLISH;
    preferences_save();
    preferences = (preferences_t){.lamp = true};
    phrases_speech = SPEECH_GERMAN;
    preferences_load();
    expect("preferences come back from the file",
           preferences.size == 2 && preferences.game == 3 && preferences.original && !preferences.lamp && preferences.fullscreen);
    expect("the language comes back from the file", phrases_speech == SPEECH_ENGLISH);
    write(games_settings_folder(), "launcher.ini", "window_size = 99\ngame = 7\nnonsense\nlanguage = xx\n");
    preferences_load();
    expect("values out of range are limited", preferences.size == WINDOW_SIZES - 1 && preferences.game == GAMES - 1);
}

static void test_games(const char *root)
{
    char name[96];
    games_refresh();
    expect("no game is there yet", games[0].state == GAME_MISSING && !games_has_language(1));
    write(root, "orig\\winter\\data.csa", "x");
    write(root, "orig\\winter\\init.txt", "\r\n\r\nSome Title 2\r\nicon.ico\r\n");
    write(root, "orig\\winter\\Data\\Word.pxw", "english");
    write(root, "orig\\winter\\languages\\en\\Word.pxw", "english");
    write(root, "orig\\winter\\languages\\de\\Word.pxw", "deutsch");
    write(options.user, "Some Title 2\\SaveGame\\First.sav", "1");
    SDL_Delay(30);
    write(options.user, "Some Title 2\\SaveGame\\Second.sav", "2");
    write(options.user, "Some Title 2\\SaveGame\\notes.txt", "no");
    games_refresh();
    const game_t *winter = &games[games_by_id("winter")];
    expect("a game without a program is only read", winter->state == GAME_READ && games[0].state == GAME_MISSING);
    expect("the engine comes from the configuration", !strcmp(winter->engine, "2008-06"));
    expect("the title comes from the game", !strcmp(winter->title, "Some Title 2"));
    expect("the newest save comes first", winter->save_count == 2 && !strcmp(winter->saves[0].name, "Second"));
    expect("the language is recognized", games_language() == 0 && games_has_language(1) && !games_has_language(2));
    games_set_language(1);
    expect("the language is changed", games_language() == 1);
    expect("a save is backed up", games_back_up(1, 0, name, sizeof name));
    games_refresh();
    expect("backups are not listed as saves", winter->save_count == 2);
    expect("a game is unloaded", games_unload(1) && winter->state == GAME_MISSING && games_was_unloaded(1));
    expect("a game that is not there cannot be unloaded", !games_unload(1) && games_was_unloaded(1));
    expect("the unloaded copy comes back", games_put_back(1) && winter->state == GAME_READ && !games_was_unloaded(1));
    expect("the saves stay when a game is unloaded", games_unload(1) && winter->save_count == 0 && games_put_back(1) && winter->save_count == 2);
    expect("unloading twice keeps one copy", games_unload(1));
    write(root, "orig\\winter\\data.csa", "new");
    games_refresh();
    expect("a new copy does not touch the unloaded one", winter->state == GAME_READ && games_was_unloaded(1) && !games_put_back(1));
    games_forget_unloaded(1);
    expect("the unloaded copy can be thrown away", !games_was_unloaded(1) && winter->state == GAME_READ);
}

static void wait_for_work(void)
{
    for (int i = 0; i < 600 && work.state == WORK_RUNNING; i++) {
        work_update();
        SDL_Delay(10);
    }
}

static void test_work(void)
{
    work_start("good", 0);
    wait_for_work();
    expect("a disc is read", work.state == WORK_DONE && work.playable && work.game == 3 && work.step == STEP_BUILD);
    work_forget();
    work_start("bad", 0);
    wait_for_work();
    expect("a failure names its reason", work.state == WORK_FAILED && !strcmp(work.error, "space") && !strcmp(work.detail, "too full"));
    work_forget();
    work_start("crash", 0);
    wait_for_work();
    expect("a tool that ends without a word is a failure", work.state == WORK_FAILED && !strcmp(work.error, "other"));
    work_forget();
    work_start("slow", 0);
    SDL_Delay(300);
    work_update();
    work_stop();
    wait_for_work();
    expect("reading can be stopped", work.state == WORK_FAILED && !strcmp(work.error, "stopped"));
}

int main(int argc, char **argv)
{
    static const char *const configs[] = {"autumn", "winter", "spring", "summer"};
    static const char *const engines[] = {"2007-12", "2008-06", "2008-11", "2008-11"};
    static const char tool[] = "import sys, time\n"
                               "kind = sys.argv[1]\n"
                               "print('step read 0.5', flush=True)\n"
                               "if kind == 'good': print('game summer\\nstep build 1.0\\ndone playable')\n"
                               "if kind == 'bad': print('error space too full')\n"
                               "if kind == 'slow': sys.stdin.readline()\n";
    char root[1024], text[128], name[64];
    if (argc < 3)
        return 2;
    SDL_snprintf(root, sizeof root, "%s\\project-%u", argv[1], (unsigned)SDL_GetPerformanceCounter());
    SDL_snprintf(options.user, sizeof options.user, "%s\\user", root);
    for (int i = 0; i < 4; i++) {
        SDL_snprintf(name, sizeof name, "config\\%s.json", configs[i]);
        SDL_snprintf(text, sizeof text, "{\n  \"title\": \"x\",\n  \"engine\": \"engine-%s\"\n}\n", engines[i]);
        write(root, name, text);
    }
    write(root, "tools\\install.py", tool);
    expect("the project folder is found", games_find_root(root));
    test_phrases();
    test_places();
    test_walking();
    test_preferences();
    test_games(root);
    SDL_strlcpy(work_python, argv[2], sizeof work_python);
    test_work();
    printf("%d failures\n", failures);
    return failures ? 1 : 0;
}
