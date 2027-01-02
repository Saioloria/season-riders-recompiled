#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

#include "controls.h"
#include "engine_info.h"
#include "gamepad.h"
#include "native32.h"
#include "options.h"
#include "saving.h"
#include "settings.h"
#include "sound.h"
#include "system.h"

const engine_info_t engine_info = {0};
const recomp_dispatch_entry_t recomp_dispatch_table[] = {{0}};
const uint32_t recomp_dispatch_count = 0;

static int failures;

static void expect(const char *what, bool right)
{
    if (right)
        return;
    printf("wrong: %s\n", what);
    failures++;
}

static bool key_is(const char *function, const char *key)
{
    return !strcmp(controls_key_name(function), key);
}

static bool button_is(const char *function, const char *button)
{
    const char *name = controls_button_name(function);
    return name && !strcmp(name, button);
}

static void test_file(void)
{
    const settings_t changed = {.classic = true, .controls_chosen = true, .invert_camera = true, .swap_sticks = true, .white_buttons = true, .wheel_known = true,
                                .hud = HUD_DETAILS, .graphics = GRAPHICS_VULKAN, .skip_logos = true, .vsync = true, .discord = true, .camera_return = RETURN_NEVER, .camera_speed = 8, .mouse_speed = 2, .swipe_speed = 7, .dead_zone = 2, .large_text = LARGE_TEXT_OFF, .hide_bar = true, .plain_letters = true, .hints = 5, .music = 3, .effects = 0, .look = LOOK_SWITCH, .language = 3, .edges = 1,
                                .rate = 4, .quality = 2, .resolution = 6, .sharpness = 3, .lowered = 1, .found = 4, .measured = 7, .measured_rows = 2160, .measured_rate = 120, .pack = "My pack"};
    controls_load();
    settings = changed;
    gamepad_vibration = false;
    controls_change("jump", SDL_SCANCODE_F, 0);
    memset(&settings, 0, sizeof settings);
    gamepad_vibration = true;
    controls_change("jump", SDL_SCANCODE_G, 0);
    settings = changed;
    gamepad_vibration = false;
    controls_save();
    memset(&settings, 0, sizeof settings);
    gamepad_vibration = true;
    controls_load();
    expect("settings come back from the file",
           settings.classic && settings.controls_chosen && settings.invert_camera && settings.swap_sticks && !settings.fullscreen && settings.white_buttons &&
               settings.camera_speed == 8 && settings.mouse_speed == 2 && settings.swipe_speed == 7 && settings.dead_zone == 2 && settings.large_text == LARGE_TEXT_OFF && settings.hide_bar && settings.plain_letters && !settings.show_hints && settings.hints == 5 && settings.music == 3 && settings.effects == 0 && !settings.autosave &&
               settings.look == LOOK_SWITCH && settings.language == 3 && settings.edges == 1 && !strcmp(settings.pack, "My pack") && settings.rate == 4 &&
               settings.hud == HUD_DETAILS && settings.graphics == GRAPHICS_VULKAN && settings.skip_logos && settings.vsync && settings.discord && settings.camera_return == RETURN_NEVER && settings.wheel_known && settings.quality == 2 && settings.resolution == 6 && settings.sharpness == 3 && settings.lowered == 1 &&
               settings.found == 4 && settings.measured == 7 && settings.measured_rows == 2160 && settings.measured_rate == 120);
    expect("vibration comes back from the file", !gamepad_vibration);
    expect("a changed key comes back from the file", key_is("jump", "G"));
    settings_switch_hints();
    expect("hints that are switched on again show all of them", settings.show_hints && !settings.hints && !settings.wheel_known);
    settings_switch_hints();
    expect("hints can be switched off", !settings.show_hints);
}

static void test_changes(void)
{
    controls_change("jump", SDL_SCANCODE_W, 0);
    expect("a key in use changes places", key_is("jump", "W") && key_is("forward", "G"));
    expect("jumping and using share a button", button_is("jump", "south") && button_is("click", "south"));
    controls_change("click", 0, gamepad_input("north"));
    expect("jumping follows the button for using", button_is("click", "north") && button_is("jump", "north") && button_is("windows", "south"));
    controls_change("click", 0, gamepad_input("south"));
    expect("both come back together", button_is("click", "south") && button_is("jump", "south") && button_is("windows", "north"));
    controls_change("jump", 0, gamepad_input("west"));
    expect("a button in use changes places", button_is("jump", "west") && button_is("brake", "east") && button_is("click", "south"));
    controls_change("jump", 0, gamepad_input("south"));
    expect("jumping may go back to the button for using", button_is("jump", "south") && button_is("click", "south"));
    controls_change("brake", 0, gamepad_input("west"));
    expect("riding faster and sprinting share a button", button_is("faster", "right_trigger") && button_is("sprint", "right_trigger"));
    controls_change("sprint", 0, gamepad_input("west"));
    expect("only the chosen function changes", button_is("faster", "right_trigger") && button_is("brake", "west") && button_is("sprint", "west"));
}

static void test_old_file(const char *path)
{
    static const char old[] = "[controller]\nbrake = right_trigger\nsprint = right_trigger\n", chosen[] = "[controller]\nbrake = right_trigger\nfaster = north\n";
    SDL_SaveFile(path, old, sizeof old - 1);
    controls_load();
    expect("an older file leaves the trigger to riding faster", button_is("brake", "west") && button_is("faster", "right_trigger"));
    SDL_SaveFile(path, chosen, sizeof chosen - 1);
    controls_load();
    expect("a button chosen for stopping stays", button_is("brake", "right_trigger") && button_is("faster", "north"));
}

static void test_extra_buttons(const char *path)
{
    SDL_RemovePath(path);
    controls_load();
    expect("what only had a key has no button yet", button_is("bag", "") && button_is("photo", "") && button_is("save", ""));
    controls_change("bag", 0, gamepad_input("left_back_1"));
    controls_change("photo", 0, gamepad_input("right_back_2"));
    controls_load();
    expect("a button at the back is kept", button_is("bag", "left_back_1") && button_is("photo", "right_back_2"));
    controls_change("quests", 0, gamepad_input("left_back_1"));
    expect("the new function takes the button over", button_is("quests", "left_back_1") && button_is("bag", ""));
    controls_change("quests", 0, gamepad_input("left_back_1"));
    expect("the same button again takes it away", button_is("quests", ""));
    controls_change("help", 0, gamepad_input("south"));
    controls_change("help", 0, gamepad_input("east"));
    controls_change("help", 0, gamepad_input("start"));
    expect("an extra shares a button that menus need", button_is("help", "start") && button_is("click", "south") && button_is("cancel", "east") && button_is("menu", "start"));
    expect("who has a button is known", !strcmp(controls_taken_by("help", gamepad_input("south")), "click") && !strcmp(controls_taken_by("help", gamepad_input("east")), "cancel") &&
                                        !strcmp(controls_taken_by("help", gamepad_input("west")), "brake") && !controls_taken_by("help", gamepad_input("left_back_2")));
    expect("turning pages leaves its button free in the world", !strcmp(controls_free_button(), "right_shoulder"));
    controls_change("help", 0, gamepad_input("right_shoulder"));
    expect("once it has a use it is not free any more", !controls_free_button() || strcmp(controls_free_button(), "right_shoulder"));
    controls_change("help", 0, gamepad_input("west"));
    expect("an extra may take any other button", button_is("help", "west") && button_is("brake", ""));
    controls_change("photo", 0, gamepad_input("south"));
    expect("an extra with a button shares it too", button_is("photo", "south") && button_is("click", "south") && button_is("jump", "south"));
    controls_change("help", 0, gamepad_input("west"));
    expect("a button that was borrowed goes back", button_is("help", "") && button_is("brake", "west"));
    controls_change("windows", 0, gamepad_input("left_back_2"));
    controls_change("help", 0, gamepad_input("west"));
    controls_make_extras_usual();
    expect("only the extras are emptied", controls_extras_are_usual() && button_is("photo", "") && button_is("brake", "west") && button_is("windows", "left_back_2"));
    controls_make_usual(true);
    expect("all of them come back", button_is("help", "") && button_is("windows", "north"));
}

static void test_old_jump(const char *path)
{
    static const char old[] = "[controller]\njump = east\nclick = south\n", other[] = "[controller]\njump = north\nclick = south\n",
                      now[] = "[controller]\nlayout = 2\njump = east\nclick = south\n";
    SDL_SaveFile(path, old, sizeof old - 1);
    controls_load();
    expect("an older file jumps with the button for using", button_is("jump", "south") && button_is("click", "south"));
    controls_change("jump", 0, gamepad_input("north"));
    expect("the old button for jumping goes on", button_is("jump", "north") && button_is("windows", "east"));
    SDL_SaveFile(path, other, sizeof other - 1);
    controls_load();
    expect("a button chosen for jumping stays", button_is("jump", "north"));
    SDL_SaveFile(path, now, sizeof now - 1);
    controls_load();
    expect("a button chosen later stays too", button_is("jump", "east"));
}

static void test_new_effects(void)
{
    settings_read("looks", "on");
    settings_read("unfinished_effects", "on");
    settings_read("light", "ultra");
    expect("an older file does not turn the new effects on", settings_edition() == EDITION_REMASTERED && !settings.filter && !settings.rain);
    settings_read("winter_mood", "on");
    expect("the Winter mood of before is the filter of the season", settings.filter == FILTER_SEASON);
    settings_read("filter", "nostalgia");
    settings_read("winter_mood", "on");
    expect("a chosen filter stays", settings.filter == FILTER_NOSTALGIA);
    settings.filter = FILTER_OFF;
}

static void test_effects_wait(void)
{
    settings.looks_off = false;
    settings.own_effects = true;
    settings.filter = FILTER_NOSTALGIA;
    settings.rain = RAIN_STRONG;
    expect("a file with effects shows the picture without them", settings_edition() == EDITION_REMASTERED && settings_style() == STYLE_ORIGINAL_PLUS);
    for (int i = 0; i < SCENE_LOOKS; i++)
        expect("no effect is offered", !settings_look_is_built((scene_look_t)i));
    expect("effects nobody sees are no change of the page", settings_are_usual() && settings_group_is_usual(GROUP_GRAPHICS));
    settings.try_effects = true;
    expect("whoever works on the effects gets them", settings_style() == STYLE_REMASTERED_PLUS && settings_look_is_built(SCENE_LIGHT) && !settings_group_is_usual(GROUP_GRAPHICS));
    settings_make_usual();
    expect("the usual settings leave the work on the effects alone", settings.try_effects && settings_style() == STYLE_ORIGINAL_PLUS && !settings.filter && !settings.rain);
    settings_read("try_effects", "off");
}

static void test_automatic(void)
{
    settings.own_effects = false;
    settings.effects_found = settings.effects_lowered = settings.found = 0;
    settings_use_style(STYLE_REMASTERED_PLUS, "");
    expect("a computer nobody knows gets the lightest effects", settings_strength() == STRENGTH_LIGHT);
    settings.found = SETTING_QUALITIES - 1;
    settings_follow_effects();
    expect("a strong computer gets more", settings_strength() == STRENGTH_HIGH);
    settings.effects_found = STRENGTH_ULTRA;
    settings_follow_effects();
    expect("the test of the computer decides", settings_strength() == STRENGTH_ULTRA);
    expect("the dearest effect goes down first", settings_lower_effects() && settings.scene[SCENE_GRASS] == GRASS_HIGH && settings.scene[SCENE_SHADOWS] == STRENGTH_ULTRA);
    settings_use_style(STYLE_ORIGINAL, "");
    settings_use_style(STYLE_REMASTERED_PLUS, "");
    expect("what was lowered stays lowered", settings.scene[SCENE_GRASS] == GRASS_HIGH);
    for (int i = 0; i < 40; i++)
        settings_lower_effects();
    expect("lowering ends", settings.effects_lowered == SETTING_STEPS && !settings_lower_effects());
    expect("Remastered+ is a change of the page", !settings_group_is_usual(GROUP_GRAPHICS));
    settings_use_style(STYLE_ORIGINAL_PLUS, "");
    expect("without Remastered+ the page is as usual", settings_group_is_usual(GROUP_GRAPHICS));
    settings_use_style(STYLE_REMASTERED_PLUS, "");
    settings_next_look(SCENE_WATER, 1);
    int water = settings.scene[SCENE_WATER];
    settings.effects_found = STRENGTH_LIGHT;
    settings_follow_effects();
    expect("an own choice is never changed", settings.own_effects && settings.scene[SCENE_WATER] == water && !settings_lower_effects());
    settings.effects_found = settings.effects_lowered = settings.found = 0;
    settings_use_strength(STRENGTH_LIGHT);
    settings_use_style(STYLE_ORIGINAL_PLUS, "");
}

static void test_levels(void)
{
    int before[SCENE_LOOKS] = {0};
    for (int i = STRENGTH_LIGHT; i < STRENGTHS; i++) {
        settings_use_strength((strength_t)i);
        bool weaker = false;
        for (int k = 0; k < SCENE_LOOKS; k++)
            weaker |= settings.scene[k] < before[k];
        expect("no part of a preset is weaker than in the one before", !weaker && memcmp(before, settings.scene, sizeof before));
        memcpy(before, settings.scene, sizeof before);
    }
    settings_use_strength(STRENGTH_LIGHT);
    expect("the lightest preset has no shadows and grass as before", settings.scene[SCENE_SHADOWS] == STRENGTH_OFF && settings.scene[SCENE_GRASS] == GRASS_AS_BEFORE);
    settings_use_strength(STRENGTH_ULTRA);
    settings_next_look(SCENE_GRASS, 1);
    expect("after ultra comes off", settings.scene[SCENE_GRASS] == GRASS_OFF && settings_strength() == STRENGTHS);
    settings_next_look(SCENE_TRACKS, 1);
    expect("tracks are off, fade or stay", settings.scene[SCENE_TRACKS] == TRACKS_OFF);
    settings_next_look(SCENE_TRACKS, -1);
    expect("and back", settings.scene[SCENE_TRACKS] == TRACKS_STAY);
    settings_read("grass", "medium");
    settings_read("tracks", "fade");
    settings_read("lamps", "off");
    settings_read("shadows", "high");
    expect("levels are read by name", settings.scene[SCENE_GRASS] == GRASS_MEDIUM && settings.scene[SCENE_TRACKS] == TRACKS_FADE && settings.scene[SCENE_LAMPS] == STRENGTH_OFF &&
                                          settings.scene[SCENE_SHADOWS] == STRENGTH_HIGH);
    settings_read("grass", "9");
    expect("a level nobody knows is off", settings.scene[SCENE_GRASS] == GRASS_OFF);
}

static void test_styles(void)
{
    int own[SCENE_LOOKS];
    for (int i = 0; i < STYLES; i++) {
        settings_use_style((style_t)i, "Pack");
        expect("a style is recognised", settings_style() == (style_t)i && settings.coarse == (i == STYLE_ORIGINAL));
    }
    expect("the style with effects takes a texture pack", !strcmp(settings.pack, "Pack"));
    settings.scene[SCENE_WATER] = STRENGTH_ULTRA;
    memcpy(own, settings.scene, sizeof own);
    settings_use_style(STYLE_ORIGINAL, "Pack");
    settings_use_style(STYLE_REMASTERED_PLUS, "Pack");
    expect("a trip to the original keeps the own effects", !memcmp(own, settings.scene, sizeof own) && settings_strength() == STRENGTHS);
    SDL_strlcpy(settings.pack, "Mine", sizeof settings.pack);
    settings_use_style(STYLE_ORIGINAL_PLUS, "Pack");
    expect("the sharper original has the textures of the disc", !settings.pack[0]);
    settings_use_style(STYLE_REMASTERED, "Pack");
    expect("the chosen pack comes back", !strcmp(settings.pack, "Mine"));
    settings_use_style(STYLE_ORIGINAL_PLUS, "");
    settings_next_style(1, "", true);
    expect("without a pack there is no remastered", settings_style() == STYLE_REMASTERED_PLUS);
    settings_next_style(-1, "", false);
    settings_next_style(1, "", false);
    expect("without effects the styles go around", settings_style() == STYLE_ORIGINAL);
    settings_use_style(STYLE_REMASTERED_PLUS, "");
    for (int i = STRENGTH_LIGHT; i < STRENGTHS; i++) {
        settings_use_strength((strength_t)i);
        expect("a strength is recognised", settings_strength() == (strength_t)i);
        settings.own_effects = true;
        settings_next_strength(1);
        expect("the next strength follows, after ultra comes automatic", i + 1 < STRENGTHS ? settings.own_effects && settings_strength() == (strength_t)(i + 1) : !settings.own_effects);
    }
    test_levels();
    settings_use_strength(STRENGTH_LIGHT);
    settings.pack[0] = 0;
}

static void test_editions(void)
{
    static const edition_t of_style[STYLES] = {EDITION_ORIGINAL, EDITION_REMASTERED, EDITION_REMASTERED, EDITION_REMASTERED_PLUS};
    int light[SCENE_LOOKS];
    memcpy(light, settings.scene, sizeof light);
    for (int i = 0; i < STYLES; i++) {
        settings_use_style((style_t)i, "");
        expect("a style belongs to one of the three pictures", settings_edition() == of_style[i]);
    }
    memset(settings.scene, 0, sizeof settings.scene);
    expect("Remastered+ has effects when all are off", !memcmp(settings_looks_of_plus(), light, sizeof light));
    settings.scene[SCENE_WATER] = 1;
    expect("one effect is enough for Remastered+", settings_edition() == EDITION_REMASTERED_PLUS && settings_looks_of_plus() == settings.scene);
    settings_use_strength(STRENGTH_LIGHT);
    settings.pack[0] = 0;
}

static void test_groups(void)
{
    settings.music = 3;
    settings.rate = 2;
    settings.scene[SCENE_GRASS] = GRASS_ULTRA;
    expect("a changed page is not the usual one", !settings_group_is_usual(GROUP_GRAPHICS) && !settings_group_is_usual(GROUP_SOUND));
    settings_reset_group(GROUP_GRAPHICS);
    expect("resetting one page leaves the others", settings_group_is_usual(GROUP_GRAPHICS) && settings.music == 3 && settings.rate == 2);
    settings_reset_group(GROUP_SOUND);
    settings_reset_group(GROUP_DISPLAY);
    expect("each page can be reset", settings_group_is_usual(GROUP_SOUND) && settings_group_is_usual(GROUP_DISPLAY));
}

static void test_windows(void)
{
    int width = 1920, height = 1080;
    settings_shape(&width, &height);
    expect("the picture fills the screen as usual", width == 1920 && height == 1080);
    settings_read("shape", "original");
    settings_shape(&width, &height);
    expect("the original shape leaves bars at the sides", width == 1440 && height == 1080);
    width = 800, height = 1000;
    settings_shape(&width, &height);
    expect("a high window has bars above and below", width == 800 && height == 600);
    width = 800, height = 600;
    settings_shape(&width, &height);
    expect("a window of the old size has no bars", width == 800 && height == 600);
    settings_read("shape", "screen");
    settings_read("window_maximized", "on");
    expect("shape and window are read from the file", !settings.old_shape && settings.maximized);
    settings.maximized = false;
}

static void test_usual(void)
{
    int language = settings.language, camera = settings.camera_speed;
    expect("changed settings are not the recommended ones", !settings_are_usual());
    settings_make_usual();
    expect("the recommended settings can be brought back", settings_are_usual() && settings.skip_logos && !settings.pack[0]);
    expect("language and speeds stay", settings.language == language && settings.camera_speed == camera);
}

static void test_mouse_buttons(void)
{
    expect("nothing lies on F11 as usual", !controls_use_key(SDL_SCANCODE_F11) && controls_use_key(SDL_SCANCODE_F4));
    controls_change("map", SDL_SCANCODE_F11, 0);
    expect("a function of the player on F11 is known", controls_use_key(SDL_SCANCODE_F11));
    controls_change("map", MOUSE_KEY + 4, 0);
    expect("a mouse button has a name", key_is("map", "Mouse 4"));
    expect("a mouse button has a picture", !strcmp(controls_key_picture("map"), "mouse_4"));
    controls_change("map", SDL_SCANCODE_N, 0);
    controls_change("map", MOUSE_KEY + 5, 0);
    controls_load();
    expect("a mouse button comes back from the file", key_is("map", "Mouse 5"));
}

static void test_loudness(void)
{
    expect("full loudness leaves the game's value", sound_loudness(SETTING_STEPS, -700) == -700);
    expect("zero is silent", sound_loudness(0, 0) == -10000);
    expect("nothing is below silence", sound_loudness(1, -9900) == -10000);
    for (int level = 1; level < SETTING_STEPS; level++)
        expect("each step is louder", sound_loudness(level, 0) < sound_loudness(level + 1, 0));
}

static void test_save_names(void)
{
    char changed[MAX_PATH];
    const char *own = "C:" FOLDER_MARK "user" FOLDER_MARK "SaveGame" FOLDER_MARK "Lisa.sav", *other = "C:" FOLDER_MARK "user" FOLDER_MARK "notes.txt";
    expect("a save of the player keeps its name", !strcmp(saving_path(own, changed, sizeof changed), own));
    expect("the player never writes into the place of the autosave",
           !strcmp(saving_path("C:" FOLDER_MARK "user" FOLDER_MARK "SaveGame" FOLDER_MARK "Lisa (auto).sav", changed, sizeof changed), own));
    expect("other files keep their names", saving_path(other, changed, sizeof changed) == other);
}

static void test_wheel(void)
{
    expect("a stick at rest chooses nothing", wheel_direction(0.2f, -0.3f) == -1);
    expect("up is the first field, then clockwise", wheel_direction(0, -1) == 0 && wheel_direction(0.8f, -0.8f) == 1 && wheel_direction(1, 0) == 2 &&
                                                        wheel_direction(0, 1) == 4 && wheel_direction(-1, 0) == 6 && wheel_direction(-0.8f, -0.8f) == 7);
}

static void test_ways(void)
{
    static const play_way_t order[] = {WAY_ORIGINAL, WAY_NOSTALGIA, WAY_REMASTERED, WAY_ORIGINAL, WAY_REMASTERED, WAY_NOSTALGIA, WAY_ORIGINAL};
    settings_t seen[WAYS];
    bool known[WAYS] = {false}, same = true, right = true;
    settings_make_usual();
    settings.classic = settings.old_shape = settings.coarse = false;
    settings.camera_speed = 7;
    for (size_t i = 0; i < SDL_arraysize(order); i++) {
        settings_use_way(order[i], "Pack");
        const bool old = order[i] == WAY_ORIGINAL;
        right &= settings_way() == order[i] && settings.classic == old && settings.old_shape == old && settings.camera_speed == 7;
        settings_t now = settings;
        memset(now.pack, 0, sizeof now.pack);
        if (!old)
            SDL_strlcpy(now.pack, settings.pack, sizeof now.pack);
        if (known[order[i]])
            same &= !memcmp(&seen[order[i]], &now, sizeof now);
        seen[order[i]] = now;
        known[order[i]] = true;
    }
    expect("each way to play sets the picture and the controls that belong to it", right);
    expect("changing the way to play and back leaves nothing behind", same);
    settings_use_way(WAY_NOSTALGIA, "Pack");
    settings.classic = true;
    settings_use_way(WAY_REMASTERED, "Pack");
    expect("the controls stay as chosen between the two sharp ways", settings.classic);
    settings_use_way(WAY_ORIGINAL, "Pack");
    settings_next_style(1, "", false);
    expect("the next style after the original way has today's controls and the whole screen", settings_style() == STYLE_ORIGINAL_PLUS && !settings.classic && !settings.old_shape);
    settings_next_style(-1, "", false);
    expect("the style alone does not bring the old controls", settings_style() == STYLE_ORIGINAL && !settings.classic && !settings.old_shape);
    settings_make_usual();
    settings.classic = false;
}

static void test_larger_texts(void)
{
    settings_make_usual();
    settings.coarse = false;
    settings.large_text = 0;
    expect("texts are larger by themselves on a small screen only", settings_text_factor(800.0f) > 1.0f && settings_text_factor(720.0f) > 1.0f && settings_text_factor(1080.0f) == 1.0f);
    settings.coarse = true;
    expect("the original picture keeps its texts", settings_text_factor(800.0f) == 1.0f);
    settings.large_text = LARGE_TEXT_ON;
    expect("larger texts can be chosen on every screen", settings_text_factor(2160.0f) > 1.0f);
    settings.large_text = LARGE_TEXT_OFF;
    settings.coarse = false;
    expect("and switched off on a small one", settings_text_factor(800.0f) == 1.0f);
    settings_make_usual();
}

int main(int count, char **arguments)
{
    char file[MAX_PATH];
    if (count < 2)
        return 2;
    snprintf(options.user, sizeof options.user, "%s", arguments[1]);
    SDL_CreateDirectory(options.user);
    snprintf(file, sizeof file, "%s/controls.ini", options.user);
    SDL_RemovePath(file);
    expect("new players start with the sharp picture and the textures of the disc", settings_are_usual() && settings_style() == STYLE_ORIGINAL_PLUS);
    test_new_effects();
    test_effects_wait();
    settings.try_effects = true;
    test_automatic();
    settings.own_effects = true;
    test_styles();
    settings.own_effects = true;
    test_editions();
    test_groups();
    test_windows();
    test_file();
    test_changes();
    test_usual();
    test_mouse_buttons();
    test_loudness();
    test_save_names();
    test_wheel();
    test_old_file(file);
    test_old_jump(file);
    test_extra_buttons(file);
    test_ways();
    test_larger_texts();
    printf("%d failures\n", failures);
    return failures != 0;
}
