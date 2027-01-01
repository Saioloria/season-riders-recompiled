#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#include "engine_info.h"
#include "mod_files.h"
#include "mods.h"
#include "native32.h"

#define ENTRY 0x88
#define ENTRIES 4
#define FILES 1024

const engine_info_t engine_info = {0};
const recomp_dispatch_entry_t recomp_dispatch_table[] = {{0}};
const uint32_t recomp_dispatch_count = 0;

static const char *root;
static int failures;

static void check(bool right, const char *what)
{
    if (!right)
        failures++, printf("wrong: %s\n", what);
}

static void put(const char *name, const void *data, size_t size)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", root, name);
    char *end = strrchr(path, '/');
    *end = 0;
    SDL_CreateDirectory(path);
    *end = '/';
    check(SDL_SaveFile(path, data, size), path);
}

static void versioned(Uint8 *data, size_t size, Uint8 version, Uint8 filling)
{
    memset(data, filling, size);
    memset(data, 0, 4);
    data[0] = version;
}

static void make_archive(void)
{
    static const struct {
        const char *name;
        Uint32 size;
        Uint8 version, filling;
    } files[ENTRIES] = {{"Data\\Horse.pme", 100, 9, 1}, {"Data\\Step.wav", 60, 0, 2}, {"Data\\Saddle.pso", 40, 8, 3}, {"Data\\Land.ter", 20, 1, 4}};
    static Uint8 archive[FILES + 400];
    Uint32 header[5] = {0x4B454547, 256, FILES, 1 << 20, ENTRIES}, place = FILES;
    memcpy(archive, header, sizeof header);
    for (int i = 0; i < ENTRIES; i++) {
        Uint8 *entry = archive + sizeof header + i * ENTRY;
        memcpy(entry, &place, 4);
        memcpy(entry + 4, &files[i].size, 4);
        strcpy((char *)entry + 8, files[i].name);
        versioned(archive + place, files[i].size, files[i].version, files[i].filling);
        place += (files[i].size + 15) / 16 * 16;
    }
    put("data.csa", archive, place);
}

static void make_mods(void)
{
    Uint8 data[200];
    versioned(data, 150, 9, 11);
    put("mods/one/HORSE.PME", data, 150);
    versioned(data, 70, 9, 22);
    put("mods/two/Data/horse.pme", data, 70);
    put("mods/two/new.pme", data, 70);
    versioned(data, 40, 10, 33);
    put("mods/two/saddle.pso", data, 40);
    put("mods/two/step.wav", "no sound", 8);
    put("mods/two/Land.ter", data, 40);
    put("mods/two/readme.md", "hello", 5);
    put("mods/off/new2.pme", data, 40);
    put("mods/two/texts.txt", "\xEF\xBB\xBF# names\nHELLO = Hi there\\nyou\n[de]\r\nBYE = Bis bald\n[sv]\nBYE = Nej\n", 70);
    put("mods/order.txt", "off off\non gone\non one\non two\n", 31);
}

static Uint32 number(Uint32 handle)
{
    Uint32 value = 0;
    check(mods_read(handle, &value, 4) == 4, "a number is read");
    return value;
}

static Uint32 find(Uint32 handle, const char *wanted, Uint32 *size)
{
    char name[ENTRY - 8];
    mods_seek(handle, 16, SDL_IO_SEEK_SET);
    Uint32 count = number(handle);
    for (Uint32 i = 0; i < count; i++) {
        mods_seek(handle, 20 + i * ENTRY, SDL_IO_SEEK_SET);
        Uint32 place = number(handle);
        *size = number(handle);
        mods_read(handle, name, sizeof name);
        if (!strcmp(name, wanted))
            return place;
    }
    return 0;
}

static void expect_file(const char *name, Uint32 size, Uint8 version, Uint8 filling)
{
    Uint8 data[200] = {0};
    Uint32 found, place = find(7, name, &found);
    check(place && found == size, name);
    check(mods_seek(7, place, SDL_IO_SEEK_SET) == place && mods_read(7, data, size) == size, "the file is read");
    check(data[0] == version && data[4] == filling && data[size - 1] == filling, name);
}

static void check_archive(void)
{
    Uint8 data[3000];
    mods_open(7, "/games/data.csa");
    mods_open(9, "/games/other.csa");
    check(mods_have(7) && !mods_have(9), "only the archive is ours");
    expect_file("Data\\Horse.pme", 70, 9, 22);
    expect_file("Data\\Step.wav", 60, 0, 2);
    expect_file("Data\\Saddle.pso", 40, 8, 3);
    expect_file("Data\\Land.ter", 20, 1, 4);
    expect_file("Data\\new.pme", 70, 9, 22);
    Uint32 size;
    check(!find(7, "Data\\new2.pme", &size), "a mod that is off adds nothing");
    Sint64 end = mods_seek(7, 0, SDL_IO_SEEK_END);
    check(end > 0 && mods_read(7, data, 10) == 0, "nothing behind the end");
    check(mods_seek(7, -10, SDL_IO_SEEK_CUR) == end - 10 && mods_read(7, data, 100) == 10, "the last bytes");
    check(mods_seek(7, -10, SDL_IO_SEEK_SET) == -1, "no place before the start");
    mods_seek(7, 0, SDL_IO_SEEK_SET);
    check(mods_read(7, data, sizeof data) == end && !memcmp(data, "GEEK", 4), "everything at once");
    mods_close(7);
    check(!mods_have(7), "closed");
}

static size_t add_text(Uint8 *data, size_t at, const char *key, const char *text)
{
    Uint32 lengths[2] = {(Uint32)strlen(key), (Uint32)strlen(text)};
    memset(data + at, 5, 8);
    memcpy(data + at + 8, &lengths[0], 4);
    memcpy(data + at + 12, key, lengths[0]);
    memcpy(data + at + 12 + lengths[0], &lengths[1], 4);
    memcpy(data + at + 16 + lengths[0], text, lengths[1]);
    return at + 16 + lengths[0] + lengths[1];
}

static void check_texts(void)
{
    Uint8 wanted[300] = {3}, *data = SDL_calloc(1, 300);
    data[0] = 3;
    size_t size = add_text(data, add_text(data, add_text(data, 16, "HELLO", "Hello"), "OTHER", "Other"), "BYE", "Tschau");
    size_t right = add_text(wanted, add_text(wanted, add_text(wanted, 16, "HELLO", "Hi there\nyou"), "OTHER", "Other"), "BYE", "Bis bald");
    data = mods_change_texts(data, &size, "de");
    check(size == right && !memcmp(data, wanted, size), "texts of a mod");
    SDL_free(data);
}

static void check_order(void)
{
    char folder[1024];
    mod_t mods[MODS];
    snprintf(folder, sizeof folder, "%s/mods", root);
    int count = mods_find(folder, mods);
    check(count == 3 && !strcmp(mods[0].name, "off") && mods[0].state == MOD_OFF && !strcmp(mods[2].name, "two") && mods[2].state == MOD_ON, "the order is kept");
    mods[2].state = MOD_BROKEN;
    mod_t first = mods[0];
    mods[0] = mods[2], mods[2] = first;
    check(mods_keep(folder, mods, count) && mods_find(folder, mods) == 3 && !strcmp(mods[0].name, "two") && mods[0].state == MOD_BROKEN, "a new order is kept");
}

int main(int argc, char **argv)
{
    root = argc > 1 ? argv[1] : "test-mods";
    make_archive();
    make_mods();
    check(mods_load(root), "there are mods");
    check_archive();
    check_texts();
    check_order();
    printf(failures ? "%d failures\n" : "all right\n", failures);
    return failures != 0;
}
