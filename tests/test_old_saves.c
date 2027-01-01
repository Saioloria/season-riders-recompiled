#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#include "games.h"
#include "old_saves.h"
#include "options.h"
#include "saves.h"

#define SIZE 4096
#define MARKS 100
#define LOCAL "user/old/.wine/drive_c/users/anna/AppData/Local/"
#define STEAM "user/old/.local/share/Steam/steamapps/compatdata/12/pfx/drive_c/users/steamuser/AppData/Local/"
#define XP "user/old/Windows.old/Documents and Settings/Anna/Local Settings/Application Data/"

static char root[900];
static int failures;

static void expect(const char *what, bool right)
{
    if (!right)
        failures++, printf("wrong: %s\n", what);
}

static void put(const char *name, const void *data, size_t size)
{
    char path[1400];
    SDL_snprintf(path, sizeof path, "%s/%s", root, name);
    char *cut = strrchr(path, '/');
    *cut = 0;
    SDL_CreateDirectory(path);
    *cut = '/';
    SDL_SaveFile(path, data, size);
}

static void put_text(const char *name, const char *text)
{
    put(name, text, strlen(text));
}

static void put_save(const char *name, int game, Uint8 mark)
{
    Uint8 data[SIZE] = {102};
    memset(data + 8, 0xFF, 4);
    for (int i = 0; i < MARKS; i++) {
        data[64 + i * 8] = 'E';
        data[65 + i * 8] = (Uint8)('1' + game);
        data[66 + i * 8] = '_';
    }
    data[SIZE - 1] = mark;
    put(name, data, sizeof data);
}

static int look(int game)
{
    games_refresh();
    old_saves_look();
    old_saves_finish();
    return old_saves_found(game);
}

int main(int argc, char **argv)
{
    const char *files[OLD_SAVES];
    SDL_snprintf(root, sizeof root, "%s/project-%u", argc > 1 ? argv[1] : "test-old-saves", (unsigned)SDL_GetPerformanceCounter());
    SDL_snprintf(options.user, sizeof options.user, "%s/user", root);
    options.seconds = 1;
    put_text("config/autumn.json", "{\"engine\": \"engine-2007-12\"}");
    put_text("runtime/code_part.c", "");
    expect("the project folder is found", games_find_root(root));
    put_save(LOCAL "Some Title 1/SaveGame/Anna.sav", 0, 1);
    expect("nothing is found for a game that is not read", !look(0));
    put_text("orig/autumn/init.txt", "Some Title 1\r\nicon.ico\r\n");
    put_text("orig/winter/init.txt", "Some Title 2\r\nicon.ico\r\n");
    expect("a save of an old installation is found", look(0) == 1 && !old_saves_found(1));
    put_save(LOCAL "Some Title 1/SaveGame/Backup/Anna.sav", 0, 9);
    put_text(LOCAL "Some Title 1/SaveGame/notes.txt", "no");
    put_text(LOCAL "Another Game/SaveGame/Other.sav", "no");
    expect("backups and other files are left alone", look(0) == 1);
    put_save(STEAM "Some Title 1/SaveGame/Copy.sav", 0, 1);
    expect("the same save in two places counts once", look(0) == 1);
    put_save(STEAM "Some Title 1/SaveGame/Berta.sav", 0, 2);
    put_save(XP "Some Title 1/SaveGame/Anna.sav", 0, 3);
    put_save(XP "Some Title 2/SaveGame/Clara.sav", 1, 1);
    expect("every place is searched", look(0) == 3 && old_saves_found(1) == 1);
    import_t result = saves_import(files, old_saves_files(0, files));
    expect("old saves are taken over", result.taken == 3 && result.game == 0 && !result.failed);
    expect("what was taken over is not offered again", !look(0) && games[0].save_count == 3 && old_saves_found(1) == 1);
    printf(failures ? "%d wrong\n" : "old saves: all right\n", failures);
    return failures != 0;
}
