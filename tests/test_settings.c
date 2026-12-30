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
                                .hud = HUD_DETAILS, .graphics = GRAPHICS_VULKAN, .skip_logos = true, .vsync = true, .discord = true, .camera_return = RETURN_NEVER, .camera_speed = 8, .mouse_speed = 2, .swipe_speed = 7, .music = 3, .effects = 0, .look = LOOK_SWITCH, .language = 3, .edges = 1,
                                .rate = 4, .quality = 2, .resolution = 6, .sharpness = 3, .lowered = 1, .found = 4, .pack = "My pack"};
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
               settings.camera_speed == 8 && settings.mouse_speed == 2 && settings.swipe_speed == 7 && settings.music == 3 && settings.effects == 0 && !settings.autosave &&
               settings.look == LOOK_SWITCH && settings.language == 3 && settings.edges == 1 && !strcmp(settings.pack, "My pack") && settings.rate == 4 &&
               settings.hud == HUD_DETAILS && settings.graphics == GRAPHICS_VULKAN && settings.skip_logos && settings.vsync && settings.discord && settings.camera_return == RETURN_NEVER && settings.wheel_known && settings.quality == 2 && settings.resolution == 6 && settings.sharpness == 3 && settings.lowered == 1 &&
               settings.found == 4);
    expect("vibration comes back from the file", !gamepad_vibration);
    expect("a changed key comes back from the file", key_is("jump", "G"));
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

static void test_presets(void)
{
    for (int i = 0; i < PRESETS; i++) {
        settings_use_preset((preset_t)i);
        expect("a preset is recognised", settings_preset() == (preset_t)i && settings.coarse == (i == PRESET_ORIGINAL));
        settings_next_preset(1);
        expect("the next preset follows", settings_preset() == (preset_t)((i + 1) % PRESETS));
    }
    settings_use_preset(PRESET_ORIGINAL);
    settings.scene[SCENE_WATER] = 3;
    expect("a changed preset is an own choice", settings_preset() == PRESETS);
    settings_use_preset(PRESET_MODERN_LIGHT);
}

static void test_editions(void)
{
    static const edition_t of_preset[PRESETS] = {EDITION_ORIGINAL, EDITION_REMASTERED, EDITION_REMASTERED_PLUS, EDITION_REMASTERED_PLUS, EDITION_REMASTERED_PLUS};
    int light[SCENE_LOOKS];
    settings_use_preset(PRESET_MODERN_LIGHT);
    memcpy(light, settings.scene, sizeof light);
    for (int i = 0; i < PRESETS; i++) {
        settings_use_preset((preset_t)i);
        expect("a preset belongs to one of the three pictures", settings_edition() == of_preset[i]);
    }
    expect("Remastered+ keeps the chosen strengths", settings_looks_of_plus() == settings.scene);
    settings_use_preset(PRESET_ORIGINAL_PLUS);
    expect("Remastered+ has looks when all are off", !memcmp(settings_looks_of_plus(), light, sizeof light));
    settings.scene[SCENE_WATER] = 1;
    expect("one look is enough for Remastered+", settings_edition() == EDITION_REMASTERED_PLUS && settings_looks_of_plus() == settings.scene);
    settings_use_preset(PRESET_MODERN_LIGHT);
}

static void test_windows(void)
{
    bool before = settings.fullscreen;
    for (int i = 0; i < WINDOW_MODES; i++) {
        settings_use_window((window_mode_t)i);
        expect("a window mode is recognised", settings_window() == (window_mode_t)i);
    }
    settings.fullscreen = true;
    settings.fullscreen = false;
    expect("leaving fullscreen brings the last window back", settings_window() == WINDOW_OLD);
    settings_read("window", "free");
    settings_read("window_maximized", "on");
    expect("the window is read from the file", settings_window() == WINDOW_FREE && settings.maximized);
    settings.maximized = false;
    settings.fullscreen = before;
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
    const char *own = "C:\\user\\SaveGame\\Lisa.sav", *other = "C:\\user\\notes.txt";
    expect("a save of the player keeps its name", !strcmp(saving_path(own, changed, sizeof changed), own));
    expect("the player never writes into the place of the autosave",
           !strcmp(saving_path("C:\\user\\SaveGame\\Lisa (auto).sav", changed, sizeof changed), own));
    expect("other files keep their names", saving_path(other, changed, sizeof changed) == other);
}

static void test_wheel(void)
{
    expect("a stick at rest chooses nothing", wheel_direction(0.2f, -0.3f) == -1);
    expect("up is the first field, then clockwise", wheel_direction(0, -1) == 0 && wheel_direction(0.8f, -0.8f) == 1 && wheel_direction(1, 0) == 2 &&
                                                        wheel_direction(0, 1) == 4 && wheel_direction(-1, 0) == 6 && wheel_direction(-0.8f, -0.8f) == 7);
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
    expect("new players start with the light modern picture", settings_are_usual() && settings_preset() == PRESET_MODERN_LIGHT);
    test_presets();
    test_editions();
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
    printf("%d failures\n", failures);
    return failures != 0;
}
