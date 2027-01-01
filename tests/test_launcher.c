#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "archive.h"
#include "downloads.h"
#include "files.h"
#include "games.h"
#include "grid.h"
#include "medals.h"
#include "options.h"
#include "pack_files.h"
#include "phrases.h"
#include "platform.h"
#include "preferences.h"
#include "saves.h"
#include "settings.h"
#include "sharpen.h"
#include "ui.h"
#include "updates.h"
#include "window.h"
#include "work.h"

static int failures;

static void expect(const char *what, bool right)
{
    if (right)
        return;
    printf("wrong: %s\n", what);
    failures++;
}

static void put_file(const char *folder, const char *name, const char *text)
{
    char path[1024];
    SDL_snprintf(path, sizeof path, "%s\\%s", folder, name);
    char *cut = strrchr(path, '\\');
    *cut = 0;
    SDL_CreateDirectory(path);
    *cut = '\\';
    SDL_SaveFile(path, text, strlen(text));
}

static bool is_there(const char *folder, const char *name)
{
    char path[1024];
    SDL_snprintf(path, sizeof path, "%s/%s", folder, name);
    return SDL_GetPathInfo(path, NULL);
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

static void test_pointer(void)
{
    static const struct {
        int size;
        float density;
        int points, pictures;
    } cases[] = {{27, 1.0f, 27, 1}, {54, 2.0f, 27, 2}, {40, 1.5f, 27, 2}, {54, 1.0f, 54, 1}};
    SDL_Surface *picture = SDL_CreateSurface(128, 128, SDL_PIXELFORMAT_ARGB8888);
    for (int i = 0; i < 4; i++) {
        int count = 0;
        SDL_Surface *made = window_pointer_picture(picture, cases[i].size, cases[i].density);
        SDL_Surface **pictures = made ? SDL_GetSurfaceImages(made, &count) : NULL;
        expect("the pointer is as large in points as it should be", made && made->w == cases[i].points && made->h == cases[i].points);
        expect("the pointer keeps every pixel of the screen", count == cases[i].pictures && pictures[count - 1]->w == cases[i].size);
        SDL_free(pictures);
        SDL_DestroySurface(made);
    }
    SDL_DestroySurface(picture);
}

static const SDL_FRect everything = {0, 0, 1280, 720};

static void show_rows(int x, int y, bool confirm, int *pressed)
{
    for (int frame = 0; frame < 2; frame++) {
        input = (input_t){.device = DEVICE_KEYBOARD, .x = frame ? 0 : x, .y = frame ? 0 : y, .confirm = !frame && confirm};
        ui_begin(0.016f, true);
        float offset = ui_list(LIST_ROWS, (SDL_FRect){0, 0, 400, 100}, true);
        for (int i = 0; i < 10; i++) {
            SDL_FRect area = {0, (float)i * 40.0f - offset, 400, 40};
            bool done = i == 4 ? ui_cell(20 + i, area, 1) : i == 5 ? ui_cell(20 + i, area, 2) : ui_item(20 + i, area);
            if (done)
                *pressed = 20 + i;
        }
        ui_list_end(400.0f);
        if (ui_item(40, (SDL_FRect){0, 200, 400, 40}))
            *pressed = 40;
        ui_end();
    }
}

static void test_pack_files(const char *root)
{
    char pack[1100];
    double megabytes = 0.0;
    SDL_PathInfo info;
    SDL_snprintf(pack, sizeof pack, "%s\\packs\\One", root);
    put_file(root, "packs\\One\\a.dds", "12345678");
    put_file(root, "packs\\One\\deeper\\b.dds", "12345678");
    put_file(root, "packs\\Two\\c.dds", "12345678");
    expect("the pictures of a pack are counted", pack_files_count(pack, &megabytes) == 2 && SDL_fabs(megabytes * 1048576.0 - 16.0) < 0.01);
    expect("a pack is deleted", pack_files_delete(pack, true) && !SDL_GetPathInfo(pack, &info));
    expect("a pack that is not there is not deleted", !pack_files_delete(pack, true));
    SDL_snprintf(pack, sizeof pack, "%s\\packs\\Two\\c.dds", root);
    expect("the pack beside it stays", SDL_GetPathInfo(pack, &info));
}

static const Uint8 made_up_mod[] = {
    0xF4, 0x74, 0xA7, 0x3B, 0xB0, 0x3F, 0xA5, 0x3F, 0xA4, 0x3F, 0xA4, 0x3F, 0xA4, 0x3F, 0xAF, 0xC6, 0xE7, 0x69, 0xB6, 0x3F, 0xA4, 0x3F, 0xA2, 0x3F,
    0xA4, 0x3F, 0xB4, 0x3F, 0xA4, 0x3F, 0xE5, 0x60, 0x94, 0x47, 0x95, 0x0D, 0x97, 0x0B, 0x91, 0x09, 0x93, 0x07, 0x8A, 0x4B, 0xC3, 0x5E, 0x66, 0xE3,
    0x62, 0x77, 0x0C, 0xF6, 0x68, 0x81, 0x62, 0xDB, 0xE9, 0x46, 0x79, 0xE6, 0x42, 0x4E, 0x8A, 0x51, 0xF4, 0x74, 0xA7, 0x3B, 0xB0, 0x3F, 0xA5, 0x3F,
    0xAC, 0x3F, 0xA4, 0x3F, 0xA4, 0x3F, 0x42, 0xAE, 0x2F, 0x3A, 0xB3, 0x3F, 0xA4, 0x3F, 0xB0, 0x3F, 0xA4, 0x3F, 0xB4, 0x3F, 0xA4, 0x3F, 0xE6, 0x60,
    0x94, 0x47, 0x9D, 0x7E, 0xE6, 0x7C, 0xE0, 0x7A, 0xE2, 0x0F, 0x8A, 0x4B, 0xC3, 0x5E, 0x66, 0xE3, 0x62, 0x77, 0x0C, 0xF6, 0x68, 0x81, 0x62, 0xDB,
    0xE9, 0x15, 0x31, 0x66, 0x05, 0x13, 0x87, 0xA6, 0xA8, 0xBC, 0x81, 0x5A, 0x3A, 0x6F, 0xEF, 0x3E, 0xA6, 0x2B, 0xA4, 0x2B, 0xA4, 0x3E, 0xA4, 0x3F,
    0xA4, 0x3F, 0xA4, 0x3F, 0xA4, 0x34, 0x5D, 0x7C, 0xF2, 0x2D, 0xA4, 0x3F, 0xA4, 0x39, 0xA4, 0x3F, 0xA4, 0x2F, 0xA4, 0x3F, 0xA4, 0x3F, 0xA4, 0x3F,
    0xA4, 0x3F, 0xA4, 0x3F, 0xA4, 0x3F, 0xA4, 0x3F, 0xA4, 0x3F, 0xA4, 0x7E, 0xFB, 0x0F, 0xDC, 0x0E, 0x96, 0x0C, 0x90, 0x0A, 0x92, 0x08, 0x9C, 0x11,
    0xD0, 0x58, 0xC5, 0x6F, 0xEF, 0x3E, 0xA6, 0x2B, 0xA4, 0x2B, 0xA4, 0x3E, 0xA4, 0x37, 0xA4, 0x3F, 0xA4, 0x3F, 0xA4, 0xD9, 0x35, 0xB4, 0xA1, 0x28,
    0xA4, 0x3F, 0xA4, 0x2B, 0xA4, 0x3F, 0xA4, 0x2F, 0xA4, 0x3F, 0xA4, 0x3F, 0xA4, 0x3F, 0xA4, 0x3F, 0xA4, 0x3F, 0xA4, 0x3F, 0xA4, 0x7F, 0xA4, 0x3F,
    0xA4, 0x7D, 0xFB, 0x0F, 0xDC, 0x06, 0xE5, 0x7D, 0xE7, 0x7B, 0xE1, 0x79, 0x94, 0x11, 0xD0, 0x58, 0xC5, 0x6F, 0xEF, 0x3A, 0xA2, 0x3F, 0xA4, 0x3F,
    0xA4, 0x3D, 0xA4, 0x3D, 0xA4, 0x43, 0xA4, 0x3F, 0xA4, 0xBA, 0xA4, 0x3F, 0xA4, 0x30, 0xA4, 0x6C, 0xCB, 0x52, 0xC1, 0x5D, 0xCB, 0x5B, 0xDD, 0x32,
    0xAE, 0x7E, 0x84, 0x52, 0xCB, 0x5B};

static bool take_part(void *data, const entry_t *entry, const void *bytes)
{
    int *right = data;
    *right += (strstr(entry->name, "_0x12345678") && entry->size == 6 && !memcmp(bytes, "stored", 6)) ||
              (strstr(entry->name, "_0x9ABCDEF0") && entry->size == 20 && !memcmp(bytes, "packed packed packed", 20));
    return true;
}

static void test_texmod(const char *root)
{
    char path[1100], note[64];
    int right = 0;
    put_file(root, "mod.tpf", "");
    SDL_snprintf(path, sizeof path, "%s\\mod.tpf", root);
    SDL_SaveFile(path, made_up_mod, sizeof made_up_mod);
    expect("a mod for TexMod is read", download_unpack_texmod(path, note, sizeof note, take_part, &right) && right == 2);
    expect("the mod names its author", !strcmp(note, "Somebody\nA mod"));
    SDL_SaveFile(path, made_up_mod, sizeof made_up_mod / 2);
    expect("a mod that is cut off is refused", !download_unpack_texmod(path, note, sizeof note, take_part, &right));
}

static void test_lists(void)
{
    int pressed = 0;
    float part;
    ui_activate(LIST_ROWS);
    ui_focus(LIST_ROWS, 0);
    show_rows(0, 0, false, &pressed);
    expect("the first row is chosen at the start", ui_focused(LIST_ROWS) == 20);
    show_rows(0, -1, false, &pressed);
    expect("up from the first row leads to the last", ui_focused(LIST_ROWS) == 40);
    show_rows(0, 1, false, &pressed);
    expect("down from the last row leads to the first", ui_focused(LIST_ROWS) == 20);
    for (int i = 0; i < 4; i++)
        show_rows(0, 1, false, &pressed);
    expect("a row with two cells counts once", ui_focused(LIST_ROWS) == 24);
    expect("a chosen row scrolls into view", ui_scrolled(LIST_ROWS, &part) > 0.0f);
    show_rows(1, 0, false, &pressed);
    expect("right leads to the second cell", ui_focused(LIST_ROWS) == 25);
    show_rows(0, 1, false, &pressed);
    expect("down leaves both cells", ui_focused(LIST_ROWS) == 26);
    show_rows(0, 0, true, &pressed);
    expect("confirming presses the chosen row once", pressed == 26 && !input.confirm);
    input = (input_t){.device = DEVICE_MOUSE, .pointer = {200, 150}, .clicked = true};
    pressed = 0;
    ui_begin(0.016f, true);
    ui_list(LIST_ROWS, (SDL_FRect){0, 0, 400, 100}, true);
    if (ui_item(23, (SDL_FRect){0, 120, 400, 40}))
        pressed = 23;
    ui_list_end(400.0f);
    if (ui_item(40, (SDL_FRect){0, 130, 400, 40}))
        pressed = 40;
    ui_end();
    expect("a row outside of the view cannot be clicked", pressed == 40);
    ui_list(LIST_TABS, everything, false);
    ui_list_end(0.0f);
}

static void put(Uint8 *at, Uint32 value)
{
    value = SDL_Swap32LE(value);
    memcpy(at, &value, sizeof value);
}

static size_t make_archive(Uint8 *data, Uint32 width, Uint32 said_width)
{
    const Uint32 start = 20 + 0x88, front = 16, size = front + 128 + width * 2 * 4;
    memset(data, 0, start + size);
    memcpy(data, "GEEK", 4);
    put(data + 16, 1);
    put(data + 20, start);
    put(data + 24, size);
    memcpy(data + 28, "Data\\One.pte", 12);
    Uint8 *picture = data + start + front;
    memcpy(picture, "DDS ", 4);
    put(picture + 12, 2);
    put(picture + 16, said_width);
    put(picture + 80, 65);
    put(picture + 88, 32);
    put(picture + 92, 0xFF0000);
    for (Uint32 i = 0; i < width * 2; i++)
        put(picture + 128 + i * 4, 0x80112233);
    return start + size;
}

static bool archive_is_read(const char *path, const Uint8 *data, size_t size)
{
    archive_t archive;
    SDL_SaveFile(path, data, size);
    if (!archive_open(&archive, path))
        return false;
    int number = archive_find(&archive, "data\\one.PTE");
    SDL_Surface *picture = archive_picture(&archive, number);
    bool ok = number == 0 && archive_find(&archive, "Data\\Two.pte") < 0 && picture && picture->w == 4 && picture->h == 2;
    if (ok) {
        const Uint8 *pixel = grid_pixel(picture, 3, 1);
        ok = pixel[0] == 0x11 && pixel[1] == 0x22 && pixel[2] == 0x33 && pixel[3] == 0x80;
    }
    SDL_DestroySurface(picture);
    archive_close(&archive);
    return ok;
}

static void test_archive(const char *root)
{
    static Uint8 data[1024];
    char path[1024];
    SDL_snprintf(path, sizeof path, "%s\\made-up.csa", root);
    size_t size = make_archive(data, 4, 4);
    expect("a picture comes out of an archive", archive_is_read(path, data, size));
    expect("an archive that is cut off is refused", !archive_is_read(path, data, size - 20) && !archive_is_read(path, data, 100) && !archive_is_read(path, data, 7));
    make_archive(data, 4, 4000);
    expect("a picture larger than its file is refused", !archive_is_read(path, data, size));
    make_archive(data, 4, 4);
    put(data + 16, 0x7FFFFFFF);
    expect("a senseless number of files is refused", !archive_is_read(path, data, size));
    memcpy(data, "NOPE", 4);
    expect("another kind of file is refused", !archive_is_read(path, data, size));
}

static SDL_Surface *make_medal(void)
{
    SDL_Surface *medal = SDL_CreateSurface(64, 64, SDL_PIXELFORMAT_ABGR8888);
    for (int y = 0; y < 64; y++) {
        for (int x = 0; x < 64; x++) {
            int away = (x - 32) * (x - 32) + (y - 32) * (y - 32);
            bool gold = away < 24 * 24, hole = away < 5 * 5, shadow = !gold && away < 28 * 28, crumb = x < 3 && y < 3;
            SDL_WriteSurfacePixel(medal, x, y, gold || crumb ? 230 : 120, gold || crumb ? 160 : 120, gold || crumb ? 20 : 124, hole ? 0 : gold || shadow || crumb ? 255 : 0);
        }
    }
    return medal;
}

static void test_medal(void)
{
    SDL_AtomicInt stop = {0};
    SDL_Surface *original = make_medal(), *clean = medals_clean(original, false, false, &stop);
    expect("a medal is cleaned", clean && clean->w == 80 && clean->h == 80);
    if (clean) {
        SDL_FPoint tip = medals_tip(clean);
        expect("the medal stays", grid_pixel(clean, 40, 25)[3] == 255 && grid_pixel(clean, 40, 25)[0] > 200);
        expect("its painted shadow is gone", grid_pixel(clean, 40, 40 + 27)[3] == 0);
        expect("its hole is open", grid_pixel(clean, 40, 40)[3] == 0);
        expect("crumbs beside it are gone", grid_pixel(clean, 9, 9)[3] == 0);
        expect("the top of the medal is found", SDL_fabsf(tip.x - 0.5f) < 0.03f && tip.y > 0.13f && tip.y < 0.22f);
    }
    SDL_DestroySurface(original);
    SDL_DestroySurface(clean);
}

static void test_sharpening(const char *network_path)
{
    size_t size;
    SDL_AtomicInt stop = {0};
    void *network = SDL_LoadFile(network_path, &size);
    SDL_Surface *little = SDL_CreateSurface(24, 12, SDL_PIXELFORMAT_ABGR8888);
    expect("a damaged network is refused", network && !sharpen_start(network, size - 4) && !sharpen(little, &stop));
    expect("the network is read", network && sharpen_start(network, size));
    for (int y = 0; y < 12; y++)
        for (int x = 0; x < 24; x++)
            SDL_WriteSurfacePixel(little, x, y, x < 12 ? 20 : 220, 100, 60, 255);
    SDL_Surface *large = sharpen(little, &stop);
    expect("a picture is four times as large", large && large->w == 96 && large->h == 48);
    if (large) {
        const Uint8 *dark = grid_pixel(large, 20, 24), *light = grid_pixel(large, 76, 24);
        expect("its colours stay", SDL_abs(dark[0] - 20) < 12 && SDL_abs(light[0] - 220) < 12 && SDL_abs(light[1] - 100) < 12 && SDL_abs(light[2] - 60) < 12);
        expect("its edge is sharp", grid_pixel(large, 44, 24)[0] < 60 && grid_pixel(large, 51, 24)[0] > 180);
    }
    SDL_SetAtomicInt(&stop, 1);
    expect("sharpening can be stopped", !sharpen(little, &stop));
    SDL_free(network);
    SDL_DestroySurface(little);
    SDL_DestroySurface(large);
}

static void test_preferences(void)
{
    preferences = (preferences_t){.size = 2, .game = 3, .original = true, .display = DISPLAY_WINDOW};
    phrases_speech = SPEECH_ENGLISH;
    preferences_save();
    preferences = (preferences_t){0};
    phrases_speech = SPEECH_GERMAN;
    preferences_load();
    expect("preferences come back from the file",
           preferences.size == 2 && preferences.game == 3 && preferences.original && preferences.display == DISPLAY_WINDOW);
    expect("the language comes back from the file", phrases_speech == SPEECH_ENGLISH);
    preferences = (preferences_t){0};
    put_file(games_settings_folder(), "launcher.ini", "lamp = on\nfullscreen = off\n");
    preferences_load();
    expect("the first launcher's settings do not open a window", preferences.display == DISPLAY_BORDERLESS);
    put_file(games_settings_folder(), "launcher.ini", "game_window = 99\ngame = 7\nnonsense\nlanguage = xx\n");
    preferences_load();
    expect("values out of range are limited", preferences.size == WINDOW_SIZES - 1 && preferences.game == GAMES - 1);
}

static void test_games(const char *root)
{
    char name[96];
    games_refresh();
    expect("no game is there yet", games[0].state == GAME_MISSING && !games_has_language(1));
    put_file(root, "orig\\winter\\data.csa", "x");
    put_file(root, "orig\\winter\\init.txt", "\r\n\r\nSome Title 2\r\nicon.ico\r\n");
    put_file(root, "orig\\winter\\Data\\Word.pxw", "english");
    put_file(root, "orig\\winter\\languages\\en\\Word.pxw", "english");
    put_file(root, "orig\\winter\\languages\\de\\Word.pxw", "deutsch");
    put_file(options.user, "Some Title 2\\SaveGame\\First.sav", "1");
    SDL_Delay(30);
    put_file(options.user, "Some Title 2\\SaveGame\\Second.sav", "2");
    put_file(options.user, "Some Title 2\\SaveGame\\notes.txt", "no");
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
    put_file(root, "orig\\winter\\mods\\Mine\\a.pte", "mine");
    put_file(root, "orig\\winter\\packs\\Sharp\\b.png", "sharp");
    expect("unloading twice keeps one copy", games_unload(1));
    put_file(root, "orig\\winter\\mods\\Newer\\a.pte", "newer");
    put_file(root, "orig\\winter\\data.csa", "new");
    games_refresh();
    expect("a new copy does not touch the unloaded one", winter->state == GAME_READ && games_was_unloaded(1) && !games_put_back(1));
    games_forget_unloaded(1);
    expect("the unloaded copy can be thrown away", !games_was_unloaded(1) && winter->state == GAME_READ);
    expect("its mods and packs stay", is_there(root, "orig/winter/mods/Mine/a.pte") && is_there(root, "orig/winter/mods/Newer/a.pte") && is_there(root, "orig/winter/packs/Sharp/b.png"));
}

static size_t make_save(Uint8 *data, int game, int marks, Uint8 mark)
{
    const size_t size = 4096;
    memset(data, 0, size);
    data[0] = 102;
    memset(data + 8, 0xFF, 4);
    for (int i = 0; i < marks; i++) {
        char text[4] = {'E', (char)('1' + game), '_', 0};
        memcpy(data + 64 + i * 8, text, 3);
    }
    data[size - 1] = mark;
    return size;
}

static void put_save(const char *root, const char *name, int game, Uint8 mark)
{
    static Uint8 data[4096];
    char path[1024];
    put_file(root, name, "x");
    SDL_snprintf(path, sizeof path, "%s\\%s", root, name);
    SDL_SaveFile(path, data, make_save(data, game, 100, mark));
}

static void test_saves(const char *root)
{
    static Uint8 data[4096];
    char paths[5][1024], packed[1024];
    const char *one[1], *names[] = {"in\\Anna.sav", "in\\other\\Anna.sav", "in\\Wild.sav", "in\\Berta.SAV", "in\\text.sav"};
    game_t *winter = &games[1], *autumn = &games[0];
    size_t size = make_save(data, 2, 100, 0);
    expect("a save tells its game", saves_game_of(data, size) == 2);
    memcpy(data + 2048, "E1_E1_E1_", 9);
    expect("a few names of another game do not matter", saves_game_of(data, size) == 2);
    expect("something else is no save", saves_game_of("hello", 5) == -1 && saves_game_of(data, 100) == -1);
    make_save(data, 1, 10, 0);
    expect("a file with few names is no save", saves_game_of(data, size) == -1);
    put_file(root, "orig\\winter\\init.txt", "\r\n\r\nSome Title 2\r\nicon.ico\r\n");
    put_save(root, names[0], 1, 1);
    put_save(root, names[1], 1, 2);
    put_save(root, names[2], 0, 1);
    put_save(root, names[3], 1, 3);
    put_file(root, names[4], "this is not a saved game");
    for (int i = 0; i < 5; i++)
        SDL_snprintf(paths[i], sizeof paths[i], "%s\\%s", root, names[i]);
    games_refresh();
    int before = winter->save_count;
    SDL_PathInfo info, again;
    one[0] = paths[0];
    platform_set_time(paths[0], SDL_SECONDS_TO_NS(1200000000LL));
    import_t result = saves_import(one, 1);
    games_refresh();
    expect("a save is imported into its game", result.taken == 1 && result.game == 1 && winter->save_count == before + 1);
    SDL_snprintf(packed, sizeof packed, "%s/Anna.sav", winter->saves_folder);
    expect("its date stays", SDL_GetPathInfo(packed, &info) && info.modify_time == SDL_SECONDS_TO_NS(1200000000LL));
    result = saves_import(one, 1);
    expect("the same save is not imported twice", !result.taken && result.known == 1);
    one[0] = paths[1];
    result = saves_import(one, 1);
    expect("another save of that name gets its own", result.taken == 1 && !strcmp(result.name, "Anna 2"));
    expect("the first one stays as it was", saves_import((const char *[]){paths[0]}, 1).known == 1);
    one[0] = paths[2];
    result = saves_import(one, 1);
    expect("a save of a game that is not read is refused", !result.taken && !result.foreign && result.missing_game == 0 && !autumn->save_count);
    one[0] = paths[4];
    result = saves_import(one, 1);
    expect("another file is refused", !result.taken && result.foreign == 1);
    one[0] = paths[3];
    expect("a save with a large ending is imported", saves_import(one, 1).taken == 1);
    games_refresh();
    int all = winter->save_count;
    SDL_snprintf(packed, sizeof packed, "%s\\in\\all", root);
    expect("all saves are exported", saves_export(packed, sizeof packed) == all);
    expect("the export has its ending", strstr(packed, ".zip") && SDL_GetPathInfo(packed, NULL));
    for (int i = 0; i < all; i++) {
        char path[1024];
        SDL_snprintf(path, sizeof path, "%s/%s.sav", winter->saves_folder, winter->saves[i].name);
        if (strncmp(winter->saves[i].name, "First", 5) && strncmp(winter->saves[i].name, "Second", 6))
            SDL_RemovePath(path);
    }
    one[0] = packed;
    result = saves_import(one, 1);
    games_refresh();
    expect("an export is imported again", result.taken == 3 && result.foreign == all - 3 && winter->save_count == all);
    SDL_snprintf(packed, sizeof packed, "%s/Anna.sav", winter->saves_folder);
    expect("the date survives the way", SDL_GetPathInfo(packed, &again) && SDL_abs((int)SDL_NS_TO_SECONDS(again.modify_time - info.modify_time)) <= 2);
    one[0] = paths[4];
    SDL_snprintf(paths[0], sizeof paths[0], "%s\\in\\broken.zip", root);
    put_file(root, "in\\broken.zip", "PK nothing");
    one[0] = paths[0];
    result = saves_import(one, 1);
    expect("a broken archive is refused", !result.taken && result.foreign == 1);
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

static void write_program(const char *root, uint8_t stamp)
{
    char path[1100], key[16];
    uint8_t program[128] = {'M', 'Z', [60] = 64, [64] = 'P', 'E', [72] = stamp};
    SDL_snprintf(path, sizeof path, "%s\\season-riders-game.exe", root);
    SDL_SaveFile(path, program, sizeof program);
    SDL_snprintf(key, sizeof key, "%08x", (unsigned)files_stamp(path));
    if (stamp == 5)
        put_file(options.user, "games\\gen\\2008-11\\code.key", key);
    SDL_Delay(20);
}

static void test_package(const char *folder)
{
    char root[1100], user[1100];
    game_t *spring = &games[2];
    SDL_snprintf(root, sizeof root, "%s\\packed", folder);
    SDL_strlcpy(user, options.user, sizeof user);
    put_file(root, "runtime\\code_part.c", "");
    put_file(root, "config\\autumn.json", "\"engine-2007-12\"");
    put_file(root, "config\\spring.json", "\"engine-2008-11\"");
    put_file(root, "clang\\LICENSE.TXT", "");
    put_file(options.user, "games\\orig\\spring\\data.csa", "x");
    put_file(options.user, "games\\orig\\spring\\PXStudioEngine.exe", "x");
    static const char *const left[] = {"orig\\spring\\PXStudioEngine.patched.exe", "gen\\2008-11\\code.dll"};
    for (size_t i = 0; i < SDL_arraysize(left); i++) {
        char path[1300];
        SDL_snprintf(path, sizeof path, "%s\\games\\%s", options.user, left[i]);
        SDL_RemovePath(path);
    }
    write_program(root, 5);
    expect("the package is found", games_find_root(root) && games_is_packed() && strstr(games_orig(), "/games/orig"));
    games_refresh();
    expect("without its code a game has to be built", spring->state == GAME_READ && games_find_outdated() == 2);
    put_file(options.user, "games\\gen\\2008-11\\code.dll", "x");
    games_refresh();
    expect("a game with its code can be played", spring->state == GAME_PLAYABLE && spring->code[0] && strstr(spring->program, "season-riders-game.exe") && games_find_outdated() == -1);
    write_program(root, 6);
    games_refresh();
    expect("a new program needs new code", spring->state == GAME_READ && games_find_outdated() == 2);
    expect("a game with old code waits for its turn", games_waits(2) && !games_waits(0));
    spring->tried = true;
    games_refresh();
    expect("a game that could not be built does not hold up the others", !games_waits(2) && games_find_outdated() == -1);
    spring->tried = false;
    put_file(options.user, "games\\orig\\spring\\PXStudioEngine.patched.exe", "x");
    write_program(root, 5);
    games_refresh();
    expect("the patched form comes first", spring->state == GAME_READ && strstr(spring->code, "2008-11-patched"));
    SDL_strlcpy(options.user, user, sizeof options.user);
}

static int play_tool(const char *kind)
{
    char line[16];
    printf("step read 0.5\n");
    if (!strcmp(kind, "good"))
        printf("game summer\nstep build 1.0\ndone playable\n");
    if (!strcmp(kind, "bad"))
        printf("error space too full\n");
    fflush(stdout);
    if (!strcmp(kind, "slow"))
        fgets(line, sizeof line, stdin);
    return strcmp(kind, "good") != 0;
}

#define PLACE "https://github.com/Saioloria/season-riders-recompiled/"
#define FILE_AT(where, name, sum) "{\"name\":\"" name "\",\"size\":52,\"digest\":\"sha256:" sum "\",\"browser_download_url\":\"" where name "\"}"
#define ANSWER(files, notes) "{\"html_url\":\"" PLACE "releases/tag/nightly\",\"author\":{\"name\":\"a \\\" }\"},\"assets\":[" files "],\"body\":\"" notes "\"}"
#define SUM "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
#define MARK "text\\n<!-- build sha=abc1234 time=1766248061 version=nightly-20261227-abc1234 -->"
#define SETUP_FILE "season-riders-nightly-20261227-abc1234-windows-x86_64-setup.exe"

static void test_updates(void)
{
    offer_t offer;
    expect("update: the setup is found behind other files", updates_read(ANSWER(FILE_AT(PLACE, "a-windows.zip", SUM) "," FILE_AT(PLACE, SETUP_FILE, SUM), MARK), &offer));
    expect("update: version, time, size and checksum", !strcmp(offer.version, "nightly-20261227-abc1234") && offer.time == 1766248061 && offer.size == 52 && !strcmp(offer.sha256, SUM) && !strcmp(offer.name, SETUP_FILE));
    expect("update: a file from another place is refused", !updates_read(ANSWER(FILE_AT("https://github.com/someone/else/", SETUP_FILE, SUM), MARK), &offer));
    expect("update: a file without a checksum is refused", !updates_read(ANSWER(FILE_AT(PLACE, SETUP_FILE, "12"), MARK), &offer));
    expect("update: a name with a folder is refused", !updates_read(ANSWER(FILE_AT(PLACE, "../x-windows-x86_64-setup.exe", SUM), MARK), &offer));
    expect("update: a release without its build is refused", !updates_read(ANSWER(FILE_AT(PLACE, SETUP_FILE, SUM), "text"), &offer));
    expect("update: half an answer is refused", !updates_read("{\"body\":\"build sha=a time=1 version=b", &offer) && !updates_read("", &offer) && !updates_read("[]", &offer));
    expect("update: only a package looks", (updates_channel() == CHANNEL_OFF) == !updates_packaged());
}

int main(int argc, char **argv)
{
    static const char *const configs[] = {"autumn", "winter", "spring", "summer"};
    static const char *const engines[] = {"2007-12", "2008-06", "2008-11", "2008-11"};
    char root[1024], text[128], name[64];
    if (argc > 2 && !strcmp(argv[1], "install"))
        return play_tool(argv[2]);
    if (argc < 3)
        return 2;
    SDL_snprintf(root, sizeof root, "%s\\project-%u", argv[1], (unsigned)SDL_GetPerformanceCounter());
    SDL_snprintf(options.user, sizeof options.user, "%s\\user", root);
    for (int i = 0; i < 4; i++) {
        SDL_snprintf(name, sizeof name, "config\\%s.json", configs[i]);
        SDL_snprintf(text, sizeof text, "{\n  \"title\": \"x\",\n  \"engine\": \"engine-%s\"\n}\n", engines[i]);
        put_file(root, name, text);
    }
    put_file(root, "runtime\\code_part.c", "");
    expect("the project folder is found", games_find_root(root));
    test_phrases();
    test_pack_files(root);
    test_texmod(root);
    test_lists();
    test_pointer();
    test_archive(root);
    test_medal();
    test_sharpening(argv[2]);
    test_preferences();
    test_games(root);
    test_saves(root);
    GetModuleFileNameA(NULL, work_program, sizeof work_program);
    test_work();
    test_package(root);
    test_updates();
    printf("%d failures\n", failures);
    return failures ? 1 : 0;
}
