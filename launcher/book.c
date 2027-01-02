#include "book.h"

#include <string.h>

#include "api.h"
#include "artwork.h"
#include "beside.h"
#include "controls.h"
#include "gamepad.h"
#include "log.h"
#include "options.h"
#include "parts.h"
#include "phrases.h"
#include "preferences.h"
#include "settings.h"
#include "crash.h"
#include "dock.h"
#include "game_files.h"
#include "mod_list.h"
#include "pack_add.h"
#include "pack_files.h"
#include "pack_maker.h"
#include "quality.h"
#include "reshade.h"
#include "reshade_setup.h"
#include "textures.h"
#include "packs.h"
#include "texture_key.h"
#include "trial_page.h"
#include "spacing.h"
#include "ui.h"
#include "updates.h"
#include "window.h"

#define TABS_LEFT 60.0f
#define TABS_WIDTH 280.0f
#define TITLE_TOP 48.0f
#define TITLE_SIZE 36.0f
#define TITLE_LINE 44.0f
#define SEARCH_TOP 108.0f
#define TABS_TOP 168.0f
#define TAB_STEP 50.0f
#define LEFT 432.0f
#define WIDTH 784.0f
#define VIEW_TOP 94.0f
#define VIEW_HEIGHT 562.0f
#define START 14.0f
#define ROW 52.0f
#define BIND_ROW 50.0f
#define TEXT_SIZE 23.0f
#define READ_SIZE 21.0f
#define READ_AFTER 14.0f
#define VALUE_WIDTH 278.0f
#define ARROW 44.0f
#define BAR 108.0f
#define KEY_MIDDLE (LEFT + WIDTH - 255.0f)
#define BUTTON_MIDDLE (LEFT + WIDTH - 85.0f)
#define CELL 150.0f
#define SEARCH 19
#define FIRST_TAB 20
#define LEAVE 30
#define FIRST_ROW 40
#define FIRST_KEY 100
#define FIRST_BUTTON 130
#define WAIT_TIME 8.0f
#define RESULT_AGAIN 2000
#define ASK_TIME 6000
#define INSET 26.0f
#define LOOK_AGAIN 1500
#define WAIT_LEAST 0.35f
#define NOTHING "\xE2\x80\x93"

typedef enum { TAB_GRAPHICS, TAB_DISPLAY, TAB_SOUND, TAB_CONTROLS, TAB_GAME, TAB_MODS, TAB_COLLECTION, TAB_ABOUT, TABS } tab_t;

typedef struct {
    phrase_t name;
    const char *key, *button, *shown_key, *shown_button;
} binding_t;

static const binding_t bindings[] = {
    {SAY_FORWARD, "forward", NULL, NULL, "left_stick_up"}, {SAY_BACKWARD, "back", NULL, NULL, "left_stick_down"},
    {SAY_LEFT, "left", NULL, NULL, "left_stick_left"},     {SAY_RIGHT, "right", NULL, NULL, "left_stick_right"},
    {SAY_JUMP, "jump", "jump", NULL, NULL},                {SAY_REAR, "brake", "brake", NULL, NULL},
    {SAY_FASTER, NULL, "faster", NULL, NULL},             {SAY_SLOWER, NULL, "slower", NULL, NULL},
    {SAY_SPRINT, "sprint", "sprint", NULL, NULL},          {SAY_KEEP_SPRINT, NULL, "keep_sprint", NULL, NULL},
    {SAY_MENU, "menu", "menu", NULL, NULL},
    {SAY_MAP, "map", "map", NULL, NULL},                   {SAY_USE, NULL, "click", "mouse_left", NULL},
    {SAY_CANCEL, NULL, "cancel", NULL, NULL},              {SAY_WINDOWS, NULL, "windows", NULL, NULL},
    {SAY_PREVIOUS, NULL, "previous", NULL, NULL},          {SAY_NEXT, NULL, "next", NULL, NULL},
    {SAY_BEHIND, "behind", "behind", NULL, NULL},
    {SAY_WHEEL, NULL, "wheel", NULL, NULL},
    {SAY_BAG, "bag", "bag", NULL, NULL},
    {SAY_RIDER, "rider", "rider", NULL, NULL},
    {SAY_HORSE, "horse", "horse", NULL, NULL},
    {SAY_QUESTS, "quests", "quests", NULL, NULL},
    {SAY_MEDALS, "medals", "medals", NULL, NULL},
    {SAY_HELP, "help", "help", NULL, NULL},
    {SAY_QUICK_SAVE, "save", "save", NULL, NULL},
    {SAY_PACK, "textures", "textures", NULL, NULL},
    {SAY_RELOAD, "reload_textures", "reload_textures", NULL, NULL},
    {SAY_OLD_PICTURE, "old_picture", "old_picture", NULL, NULL},
    {SAY_PHOTO, "photo", "photo", NULL, NULL},
    {SAY_NEXT_FILTER, "filter", "filter", NULL, NULL},
    {SAY_SHOW_RATE, "show_frame_rate", "show_frame_rate", NULL, NULL},
};

static tab_t tab;
static char query[32];
static float top, waited, inset;
static int row_id, waiting, dragged;
static bool released;
static menu_action_t action;

static const struct {
    phrase_t name;
    const char *words;
} also[] = {
    {SAY_CAMERA_SPEED, "Sensitivität sensitivity Kamera camera Tempo speed Stick"},
    {SAY_MOUSE_SPEED, "Sensitivität sensitivity Kamera camera Tempo speed"},
    {SAY_SWIPE_SPEED, "Sensitivität sensitivity Kamera camera Tempo speed Touchpad Steam Controller Deck"},
    {SAY_FRAME_RATE, "Bildrate frame rate Hz Hertz Limit frames"},
    {SAY_SHOW_RATE, "Bildrate frame rate F3 overlay debug"},
    {SAY_BAR, "Leiste Oberfläche interface HUD Level Anzeige display"},
    {SAY_BAR_HIDES, "Leiste ausblenden verstecken hide HUD Controller Handheld Steam Deck"},
    {SAY_LARGER_TEXTS, "Schrift Schriftgröße Fenster größer font size text Handheld Steam Deck lesen read"},
    {SAY_BUBBLES, "Schrift Großbuchstaben Kleinbuchstaben Gespräch Dialog dialogue Text font capitals uppercase lowercase lesen read"},
    {SAY_PHOTO, "Screenshot Bild Bildschirmfoto picture Kamera F12"},
    {SAY_HINTS, "Hilfe help Tipps tips Knöpfe buttons Tutorial erklären explain Controller"},
    {SAY_UPDATES, "Version Kanal channel nightly stable neu new"},
    {SAY_BESIDE, "portabel portable tragbar Ordner folder Stick USB Speicherort Handheld Steam Deck Spielstände saves"},
    {SAY_FILTER, "Winterstimmung Winter mood Stimmung Farben colours Look Jahreszeit season Nostalgie nostalgia"},
    {SAY_FILTER_STRENGTH, "Farben colours Look Stimmung mood"},
    {SAY_RAIN, "Wetter weather Pfützen puddles nass wet"},
    {SAY_BLOOM, "Leuchten Schein glow"},
    {SAY_RAYS, "Licht light god rays Sonne sun"},
    {SAY_VIGNETTE, "Ecken Rand dunkel corners dark"},
    {SAY_FOCUS, "Unschärfe blur DOF"},
    {SAY_TRIAL, "Benchmark Leistung FPS automatisch automatic"},
    {SAY_MEASURE, "Benchmark Computertest test Leistung performance speed FPS automatisch automatic"},
    {SAY_COMPARE_WAYS, "Stil style Original Nostalgie Nostalgia Remastered FPS Bild picture"},
    {SAY_LIGHT, "Licht light Sonne sun Ecken corners AO ambient occlusion"},
    {SAY_SHADOWS, "Schatten shadow Licht light Sonne sun FPS"},
    {SAY_GRASS, "Wiese Halme Büschel meadow blades tufts FPS"},
    {SAY_WIND, "Baum Blätter Laub Bewegung movement leaves tree"},
    {SAY_TRACKS, "Hufspuren Fußspuren Abdruck hoof prints footprints"},
    {SAY_SNOW, "Schnee Dicke Glitzern glitter thickness"},
    {SAY_WATER, "Fluss See Wellen Spiegelung Pfützen river lake waves reflection puddles"},
    {SAY_LAMPS, "Lampe Laterne lamp lantern Fenster window Licht light"},
    {SAY_AIR, "Blüten Blätter Laub Schneefall Nebel Staub petals leaves snowfall mist dust"},
    {SAY_STYLE, "Grafik graphics Original Remastered Modern Looks Aussehen Vorlage preset"},
    {SAY_STRENGTH, "Shader Schatten shadows Licht light Looks Aussehen"},
    {SAY_SHAPE, "4:3 16:9 Seitenverhältnis Breitbild widescreen Balken bars"},
    {SAY_VSYNC, "FPS tearing sync"},
    {SAY_QUALITY, "Grafik graphics FPS"},
    {SAY_RESOLUTION, "4K Skalierung scaling FPS"},
    {SAY_SMOOTHER_EDGES, "Weichere Kanten smoother antialiasing MSAA AA FPS"},
    {SAY_DISTANT_TEXTURES, "Ferne Texturen Texturfilterung distant textures anisotrop anisotropic filter"},
    {SAY_GAME_DISPLAY, "Spiel game Vollbild fullscreen window Fenster randlos borderless halb half komplett complete"},
    {SAY_DOCK, "Vollbild fullscreen Finder Menüleiste menu bar"},
    {SAY_LAUNCHER_DISPLAY, "Vollbild fullscreen window Fenster randlos borderless"},
    {SAY_WINDOW_SIZE, "Vollbild fullscreen resolution"},
    {SAY_PACK, "KI AI upscaling HD Mods"},
    {SAY_ADD_ZIP, "Mods Texturen textures Import"},
    {SAY_ADD_FOLDER, "Mods Texturen textures Import"},
    {SAY_OPEN_MODS, "Mods Dateien files"},
    {SAY_RESHADE_LOOK, "Preset Filter Shader"},
    {SAY_PLAYING, "Verbesserungen improvements original KI AI klassisch classic"},
    {SAY_SHARP_PICTURES, "KI AI upscaling"},
    {SAY_MODEL, "KI AI upscaling HD"},
    {SAY_GRAPHICS, "DirectX 12 DX12 D3D Vulkan renderer FPS"},
    {SAY_RESHADE, "Shader Filter Effekte effects"},
    {SAY_VIBRATION, "Rumble Controller"},
    {SAY_SWAP, "Sticks tauschen swap Controller"},
    {SAY_DEAD_ZONE, "Totzone Deadzone Stick Drift driften Controller"},
    {SAY_MUSIC, "Lautstärke volume Ton sound"},
    {SAY_EFFECTS, "Lautstärke volume Ton sound"},
};

static bool speaks_of(phrase_t name, const char *word)
{
    if (SDL_strcasestr(phrase(name), word))
        return true;
    for (size_t i = 0; i < SDL_arraysize(also); i++)
        if (also[i].name == name && SDL_strcasestr(also[i].words, word))
            return true;
    return false;
}

static bool wanted(phrase_t name)
{
    char words[sizeof query], *rest = NULL;
    SDL_strlcpy(words, query, sizeof words);
    for (char *word = SDL_strtok_r(words, " ", &rest); word; word = SDL_strtok_r(NULL, " ", &rest))
        if (!speaks_of(name, word))
            return false;
    return true;
}

static void gap(float height)
{
    if (!*query)
        top += height;
}

static void show_tab(tab_t wanted)
{
    tab = wanted;
    waiting = 0;
    ui_focus(LIST_TABS, FIRST_TAB + (int)wanted);
    ui_focus(LIST_ROWS, 0);
}

void book_open(void)
{
    *query = 0;
    ui_typing = false;
    show_tab(TAB_GRAPHICS);
    ui_activate(LIST_TABS);
}

bool book_waits(void)
{
    return waiting != 0;
}

static void end_search(void)
{
    *query = 0;
    ui_typing = false;
    show_tab(tab);
}

static void take_search(void)
{
    if (input.search) {
        ui_typing = true;
        ui_focus(LIST_TABS, SEARCH);
        ui_activate(LIST_TABS);
    }
    if (!ui_typing)
        return;
    size_t length = strlen(query);
    if (input.erase && length) {
        const char *end = query + length;
        SDL_StepBackUTF8(query, &end);
        query[end - query] = 0;
    }
    SDL_strlcat(query, input.text, sizeof query);
    if (input.erase || *input.text)
        ui_focus(LIST_ROWS, 0);
    if (input.confirm || input.y > 0) {
        ui_typing = false;
        if (*query)
            ui_activate(LIST_ROWS);
        input.confirm = false;
        input.y = 0;
    }
}

bool book_back(void)
{
    if (ui_typing || *query) {
        end_search();
        ui_activate(LIST_TABS);
        return true;
    }
    if (ui_active() != LIST_ROWS)
        return false;
    ui_activate(LIST_TABS);
    return true;
}

void book_turn(int by)
{
    end_search();
    ui_activate(LIST_TABS);
    show_tab((tab_t)((tab + by + TABS) % TABS));
}

static void name_row(int id, const char *name)
{
    float warm = id ? ui_warmth(id) : 0.0f, middle = top + ROW / 2.0f, width = draw_text_width(FONT_TEXT, TEXT_SIZE, name), x = LEFT + inset + 7.0f * warm;
    parts_mark(x - 6.0f, middle + 11.0f, width + 32.0f, 11.0f, warm, 1.0f);
    draw_text(FONT_TEXT, TEXT_SIZE, x, middle + 7.6f, ALIGN_LEFT, id ? draw_mix(parts_text, parts_white, warm) : draw_color("#7d89a6", 1.0f), name);
}

static bool over_arrow(bool right)
{
    float x = LEFT + WIDTH - (right ? ARROW : VALUE_WIDTH);
    return ui_over((SDL_FRect){x, top, ARROW, ROW});
}

static int row_step(int id, bool whole_row)
{
    bool pressed = ui_item(id, (SDL_FRect){LEFT - 8.0f, top, WIDTH + 16.0f, ROW}), mouse = input.device == DEVICE_MOUSE;
    int step = ui_change(id);
    if (pressed && mouse && (over_arrow(false) || over_arrow(true)))
        step = over_arrow(true) ? 1 : -1;
    else if (pressed && (whole_row || !mouse))
        step = 1;
    for (int i = 0; i < 2; i++) {
        bool lit = mouse && ui_pointed(id) && over_arrow(i == 1);
        parts_arrow(LEFT + WIDTH - (i ? ARROW : VALUE_WIDTH * 2.0f - ARROW) / 2.0f, top + ROW / 2.0f, i == 1, lit ? 1.0f : 0.62f + 0.3f * ui_warmth(id));
    }
    return step;
}

static int choice(phrase_t name, const char *value)
{
    if (!wanted(name))
        return 0;
    int id = row_id++, step = row_step(id, true);
    name_row(id, phrase(name));
    draw_fitting(FONT_BOLD, TEXT_SIZE, LEFT + WIDTH - VALUE_WIDTH / 2.0f, top + ROW / 2.0f + 7.6f, VALUE_WIDTH - ARROW * 2.0f, ALIGN_CENTER, parts_white, value);
    top += ROW;
    return step;
}

static bool act(phrase_t name, const char *value)
{
    if (!wanted(name))
        return false;
    int id = row_id++;
    bool pressed = ui_item(id, (SDL_FRect){LEFT - 8.0f, top, WIDTH + 16.0f, ROW});
    name_row(id, phrase(name));
    draw_fitting(FONT_BOLD, TEXT_SIZE, LEFT + WIDTH - VALUE_WIDTH / 2.0f, top + ROW / 2.0f + 7.6f, VALUE_WIDTH - ARROW * 2.0f, ALIGN_CENTER, parts_white, value);
    top += ROW;
    return pressed;
}

static void closed_row(phrase_t name)
{
    if (!wanted(name))
        return;
    int id = row_id++;
    const float warm = ui_warmth(id), x = LEFT + SLIDE * warm;
    const SDL_FColor quiet = draw_mix(draw_color("#7d89a6", 1.0f), draw_color("#a3aec7", 1.0f), warm);
    ui_item(id, (SDL_FRect){LEFT - 8.0f, top, WIDTH + 16.0f, ROW});
    parts_mark(x - 6.0f, top + ROW / 2.0f + 11.0f, draw_text_width(FONT_TEXT, TEXT_SIZE, phrase(name)) + 32.0f, 11.0f, warm, 0.5f);
    draw_text(FONT_TEXT, TEXT_SIZE, x, top + ROW / 2.0f + 7.6f, ALIGN_LEFT, quiet, phrase(name));
    draw_fitting(FONT_TEXT, TEXT_SIZE, LEFT + WIDTH - VALUE_WIDTH / 2.0f, top + ROW / 2.0f + 7.6f, VALUE_WIDTH - ARROW * 2.0f, ALIGN_CENTER, quiet, phrase(SAY_LATER));
    top += ROW;
}

static bool toggle(phrase_t name, bool *flag, phrase_t on, phrase_t off)
{
    if (!choice(name, phrase(*flag ? on : off)))
        return false;
    *flag = !*flag;
    return true;
}

static bool slider(phrase_t name, int *value, int least)
{
    if (!wanted(name))
        return false;
    int id = row_id++, before = *value;
    float left = LEFT + WIDTH - VALUE_WIDTH + ARROW + 6.0f, middle = top + ROW / 2.0f;
    char percent[16];
    bool over = ui_over((SDL_FRect){left - 10.0f, top + 4.0f, BAR + 20.0f, ROW - 8.0f}), grabs = over && input.clicked && input.device == DEVICE_MOUSE;
    int step = row_step(id, false);
    *value = SDL_clamp(*value + step, least, SETTING_STEPS);
    if (grabs)
        dragged = id;
    if (!input.held)
        dragged = 0;
    if (dragged == id)
        *value = SDL_clamp((int)SDL_roundf((input.pointer.x - left) / BAR * SETTING_STEPS), least, SETTING_STEPS);
    float at = BAR * (float)*value / SETTING_STEPS;
    SDL_snprintf(percent, sizeof percent, "%d %%", *value * 100 / SETTING_STEPS);
    name_row(id, phrase(name));
    draw_box((SDL_FRect){left, middle - 4.0f, BAR, 8.0f}, draw_color("#33405e", 1.0f));
    draw_box((SDL_FRect){left, middle - 4.0f, at, 8.0f}, parts_white);
    parts_knob(left + at, middle);
    draw_text(FONT_BOLD, 20.0f, LEFT + WIDTH - ARROW - 1.0f, middle + 6.8f, ALIGN_RIGHT, parts_white, percent);
    top += ROW;
    return *value != before;
}

static bool link(phrase_t name)
{
    if (!wanted(name))
        return false;
    int id = row_id++;
    bool pressed = ui_item(id, (SDL_FRect){LEFT - 8.0f, top, WIDTH + 16.0f, ROW});
    name_row(id, phrase(name));
    top += ROW;
    return pressed;
}

static void paragraph(const char *text)
{
    if (*query)
        return;
    top += draw_paragraph(FONT_TEXT, READ_SIZE, LEFT + inset, parts_baseline(top, READ_SIZE * LINE_HEIGHT, READ_SIZE), 620.0f - inset, READ_SIZE * LINE_HEIGHT, draw_color("#d5dbe8", 1.0f), text) + READ_AFTER;
    ui_explained(top - READ_AFTER);
}

static void heading_of(const char *text)
{
    if (*query)
        return;
    top += top > VIEW_TOP + START ? 18.0f : 0.0f;
    draw_text(FONT_BOLD, 19.0f, LEFT, top + 24.0f, ALIGN_LEFT, parts_quiet, text);
    top += 34.0f;
}

static void heading(phrase_t name)
{
    heading_of(phrase(name));
}

static void draw_playing(void)
{
    static Uint64 asked;
    bool usual = settings_are_usual();
    if (choice(SAY_PLAYING, phrase(preferences.original ? SAY_NO_PACK : usual ? SAY_RECOMMENDED : SAY_OWN_CHOICE))) {
        preferences.original = !preferences.original;
        preferences_save();
    }
    if (preferences.original || usual) {
        asked = 0;
    } else {
        bool sure = asked && SDL_GetTicks() - asked < ASK_TIME;
        if (act(SAY_RECOMMEND, phrase(sure ? SAY_RECOMMEND_REALLY : SAY_RECOMMEND_NOW))) {
            asked = sure ? 0 : SDL_GetTicks();
            if (sure) {
                settings_make_usual();
                controls_save();
            }
        }
    }
    paragraph(phrase(SAY_PLAYING_NOTE));
    gap(14.0f);
}

static void draw_reset(group_t group)
{
    static Uint64 asked[GROUPS];
    if (*query || settings_group_is_usual(group)) {
        asked[group] = 0;
        return;
    }
    bool sure = asked[group] && SDL_GetTicks() - asked[group] < ASK_TIME;
    gap(10.0f);
    if (!act(SAY_RESET_PAGE, phrase(sure ? SAY_RECOMMEND_REALLY : SAY_RECOMMEND_NOW)))
        return;
    asked[group] = sure ? 0 : SDL_GetTicks();
    if (sure) {
        settings_reset_group(group);
        controls_save();
    }
}

static void draw_beside(void)
{
    if (!beside_is_possible())
        return;
    bool on = beside_is_on();
    if (toggle(SAY_BESIDE, &on, SAY_ON, SAY_OFF))
        beside_turn(on);
    paragraph(phrase(on == beside_is_used() ? SAY_BESIDE_WHAT : SAY_BESIDE_NEXT));
}

static void draw_game_page(void)
{
    static int language = -1;
    bool any = false;
    for (int i = 0; i < GAME_LANGUAGES; i++)
        any |= games_has_language(i);
    if (any && (language < 0 || !games_has_language(language)))
        language = games_language();
    draw_playing();
    int step = any ? choice(SAY_GAME_LANGUAGE, game_language_names[language]) : 0;
    for (int i = 0; step && i < GAME_LANGUAGES; i++) {
        language = (language + step + GAME_LANGUAGES) % GAME_LANGUAGES;
        if (games_has_language(language)) {
            games_set_language(language);
            break;
        }
    }
    if (choice(SAY_LAUNCHER_LANGUAGE, phrases_speech == SPEECH_GERMAN ? "Deutsch" : "English")) {
        phrases_speech = phrases_speech == SPEECH_GERMAN ? SPEECH_ENGLISH : SPEECH_GERMAN;
        preferences_save();
    }
    if (toggle(SAY_AUTOSAVE, &settings.autosave, SAY_ON, SAY_OFF))
        controls_save();
    if (toggle(SAY_BAR, &settings.modern_bar, SAY_MODERN, SAY_ORIGINAL))
        controls_save();
    if (toggle(SAY_BAR_HIDES, &settings.hide_bar, SAY_OFF, SAY_ON))
        controls_save();
    paragraph(phrase(SAY_BAR_HIDES_WHAT));
    static const phrase_t sizes[LARGE_TEXTS] = {SAY_AUTOMATIC, SAY_ON, SAY_OFF};
    int other = choice(SAY_LARGER_TEXTS, phrase(sizes[settings.large_text]));
    if (other) {
        settings.large_text = (settings.large_text + other + LARGE_TEXTS) % LARGE_TEXTS;
        controls_save();
    }
    paragraph(phrase(SAY_LARGER_TEXTS_WHAT));
    if (toggle(SAY_BUBBLES, &settings.plain_letters, SAY_BUBBLES_NORMAL, SAY_BUBBLES_COMIC))
        controls_save();
    paragraph(phrase(SAY_BUBBLES_WHAT));
    bool hints = settings.show_hints;
    if (toggle(SAY_HINTS, &hints, SAY_ON, SAY_OFF)) {
        settings_switch_hints();
        controls_save();
    }
    paragraph(phrase(SAY_HINTS_WHAT));
    if (toggle(SAY_DISCORD, &settings.discord, SAY_ON, SAY_OFF))
        controls_save();
    if (updates_packaged()) {
        static const phrase_t channels[] = {[CHANNEL_OFF] = SAY_OFF, [CHANNEL_STABLE] = SAY_CHANNEL_STABLE, [CHANNEL_NIGHTLY] = SAY_CHANNEL_NIGHTLY};
        channel_t channel = updates_channel();
        int by = choice(SAY_UPDATES, phrase(channels[channel]));
        if (by) {
            preferences.updates = CHANNEL_OFF + ((int)channel - CHANNEL_OFF + by + 3) % 3;
            preferences_save();
            updates_look();
        }
    }
    draw_beside();
    if (toggle(SAY_SKIP_LOGOS, &settings.skip_logos, SAY_ON, SAY_OFF))
        controls_save();
    if (!preferences.original && toggle(SAY_SHARP_PICTURES, &preferences.plain_pictures, SAY_AS_ON_DISC, SAY_SHARPENED))
        preferences_save();
    if (!any)
        paragraph(phrase(SAY_LANGUAGE_LATER));
}

static void open_inside(const char *folder, const char *name)
{
    char path[700], url[720];
    SDL_snprintf(path, sizeof path, "%s/%s", folder, name);
    SDL_CreateDirectory(path);
    SDL_snprintf(url, sizeof url, "file:///%s", path);
    if (!window_show_outside(url))
        log_line("%s does not open: %s", path, SDL_GetError());
}

#ifdef _WIN32
static void draw_reshade_look(void)
{
    static char names[RESHADE_LOOKS][RESHADE_LOOK];
    char shown[RESHADE_LOOK];
    int chosen, count = reshade_setup_looks(names, &chosen);
    if (!count)
        return;
    SDL_strlcpy(shown, chosen < 0 ? NOTHING : names[chosen], sizeof shown);
    char *ending = strrchr(shown, '.');
    if (ending)
        *ending = 0;
    int step = choice(SAY_RESHADE_LOOK, shown);
    if (step)
        reshade_setup_choose(names[chosen < 0 ? 0 : (chosen + step + count) % count]);
}

static void draw_reshade(void)
{
    char text[64];
    reshade_state_t state = reshade_setup_state();
    if (state == RESHADE_THERE) {
        SDL_strlcpy(text, phrase(settings.reshade ? SAY_ON : SAY_OFF), sizeof text);
    } else if (state == RESHADE_LOADING) {
        SDL_strlcpy(text, phrase(SAY_RESHADE_LOADING), sizeof text);
    } else {
        SDL_snprintf(text, sizeof text, phrase(SAY_RESHADE_LOAD), RESHADE_MEGABYTES);
    }
    if ((state == RESHADE_THERE ? choice(SAY_RESHADE, text) != 0 : act(SAY_RESHADE, text)) && state != RESHADE_LOADING) {
        settings.reshade = state != RESHADE_THERE || !settings.reshade;
        controls_save();
        if (state != RESHADE_THERE)
            reshade_setup_start();
    }
    if (state == RESHADE_FAILED)
        paragraph(phrase(SAY_NO_NET));
    paragraph(phrase(SAY_RESHADE_WHAT));
    if (state == RESHADE_THERE)
        draw_reshade_look();
    if (state == RESHADE_THERE && link(SAY_RESHADE_FOLDER))
        open_inside(games_settings_folder(), RESHADE_FOLDER);
}
#endif

static bool setting(phrase_t name, int *value, int count, const char *text)
{
    int step = choice(name, text);
    if (!step)
        return false;
    *value = (*value + step + count) % count;
    controls_save();
    return true;
}

static const char *by_itself(const char *what)
{
    static char text[64];
    SDL_snprintf(text, sizeof text, phrase(SAY_BY_ITSELF), what);
    return text;
}

typedef enum { VULKAN_UNKNOWN, VULKAN_ASKED, VULKAN_NOT_HERE, VULKAN_WORKS } vulkan_state_t;
static SDL_AtomicInt vulkan;

static int SDLCALL ask_for_vulkan(void *unused)
{
    (void)unused;
    SDL_SetAtomicInt(&vulkan, api_works(GRAPHICS_VULKAN) || api_works(GRAPHICS_DIRECTX12) ? VULKAN_WORKS : VULKAN_NOT_HERE);
    return 0;
}

static void draw_graphics(void)
{
    static const char *const names[SETTING_GRAPHICS] = {NULL, NULL, "DirectX 12", "Vulkan"};
    if (SDL_CompareAndSwapAtomicInt(&vulkan, VULKAN_UNKNOWN, VULKAN_ASKED))
        SDL_DetachThread(SDL_CreateThread(ask_for_vulkan, "vulkan", NULL));
    int state = SDL_GetAtomicInt(&vulkan);
    static bool failed;
    static Uint64 next;
    if (SDL_GetTicks() >= next)
        failed = api_failed(settings.graphics == GRAPHICS_DIRECTX12 ? GRAPHICS_DIRECTX12 : GRAPHICS_VULKAN);
    next = SDL_GetTicks() >= next ? SDL_GetTicks() + LOOK_AGAIN : next;
    int before = settings.graphics;
    if (settings.graphics == GRAPHICS_DIRECTX9)
        settings.graphics = GRAPHICS_AUTOMATIC;
    if (setting(SAY_GRAPHICS, &settings.graphics, SETTING_GRAPHICS,
                settings.graphics ? names[settings.graphics] : by_itself(names[failed || settings.reshade ? GRAPHICS_DIRECTX12 : GRAPHICS_VULKAN]))) {
        if (settings.graphics == GRAPHICS_DIRECTX9)
            settings.graphics = before == GRAPHICS_DIRECTX12 ? GRAPHICS_AUTOMATIC : GRAPHICS_DIRECTX12;
        controls_save();
        api_forget_failure();
        failed = false;
    }
    if (state == VULKAN_NOT_HERE)
        paragraph(phrase(SAY_VULKAN_MISSING));
    else if (failed)
        paragraph(phrase(SAY_VULKAN_FAILED));
    else if (settings.reshade && settings.graphics != GRAPHICS_DIRECTX12)
        paragraph(phrase(SAY_RESHADE_ONLY_12));
    else
        paragraph(phrase(SAY_VULKAN_WHAT));
}

static const char *of_level(phrase_t name)
{
    return by_itself(phrase(name));
}

static void draw_quality(void)
{
    static const phrase_t names[QUALITIES] = {SAY_LOW, SAY_MEDIUM, SAY_HIGH, SAY_HIGHEST};
    char text[32], found[64], what[256];
    SDL_Rect screen = {0, 0, 1920, 1080};
    quality_t level = quality_level();
    if (setting(SAY_QUALITY, &settings.quality, SETTING_QUALITIES, settings.quality ? phrase(names[level]) : of_level(names[level]))) {
        settings.lowered = settings.resolution = settings.sharpness = 0;
        settings.edges = EDGES_AUTOMATIC;
        controls_save();
    }
    SDL_GetDisplayBounds(SDL_GetPrimaryDisplay(), &screen);
    const SDL_DisplayMode *mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
    const float density = mode ? SDL_max(mode->pixel_density, 1.0f) : 1.0f;
    screen.w = (int)((float)screen.w * density + 0.5f);
    screen.h = (int)((float)screen.h * density + 0.5f);
    float scale = quality_scale(screen.w, screen.h);
    settings_times(text, sizeof text, scale, phrases_speech == SPEECH_GERMAN);
    SDL_snprintf(found, sizeof found, phrase(SAY_BY_ITSELF), text);
    setting(SAY_RESOLUTION, &settings.resolution, SETTING_RESOLUTIONS, settings.resolution ? text : found);
    SDL_snprintf(what, sizeof what, phrase(SAY_RESOLUTION_WHAT), screen.w, screen.h);
    paragraph(what);
    setting(SAY_SMOOTHER_EDGES, &settings.edges, SETTING_EDGES,
            settings.edges == EDGES_AUTOMATIC ? by_itself(level ? settings_edges[level] : phrase(SAY_OFF)) : settings.edges ? settings_edges[settings.edges] : phrase(SAY_OFF));
    setting(SAY_DISTANT_TEXTURES, &settings.sharpness, SETTING_SHARPNESSES,
            !settings.sharpness ? by_itself(level == LEVEL_LOW ? phrase(SAY_OFF) : level == LEVEL_MEDIUM ? "4x" : "16x") : settings.sharpness > 1 ? settings_sharpnesses[settings.sharpness] : phrase(SAY_OFF));
}

static void draw_mac_display(void)
{
    static const phrase_t names[] = {SAY_IN_WINDOW, SAY_FRAMELESS, SAY_BORDERLESS};
    int now = !settings.fullscreen ? 0 : settings.half_fullscreen ? 1 : 2, step = choice(SAY_GAME_DISPLAY, phrase(names[now]));
    if (step) {
        now = (now + step + 3) % 3;
        settings.fullscreen = now != 0;
        settings.half_fullscreen = now == 1;
        controls_save();
    }
    if (settings.fullscreen && !settings.half_fullscreen && toggle(SAY_DOCK, &settings.dock_at_edge, SAY_ON, SAY_OFF))
        controls_save();
    if (settings.fullscreen && wanted(SAY_DOCK))
        paragraph(phrase(SAY_DOCK_WHAT));
}

static void draw_window_size(void)
{
    char size[32], found[64];
    int width, height;
    preferences_window_size(&width, &height);
    SDL_snprintf(size, sizeof size, "%d x %d", width, height);
    SDL_snprintf(found, sizeof found, phrase(SAY_BY_ITSELF), size);
    int step = choice(SAY_WINDOW_SIZE, preferences.size ? size : found);
    if (!step)
        return;
    do
        preferences.size = (preferences.size + step + WINDOW_SIZES) % WINDOW_SIZES;
    while (!preferences_size_fits(preferences.size));
    preferences_save();
}

static const char *rate_name(void)
{
    static char text[48];
    const SDL_DisplayMode *mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
    if (settings.rate != RATE_MONITOR)
        return settings.rate == RATE_UNLIMITED ? phrase(SAY_UNLIMITED) : settings_rates[settings.rate];
    if (!mode || mode->refresh_rate < 1.0f)
        return phrase(SAY_LIKE_MONITOR);
    SDL_snprintf(text, sizeof text, "%s (%d)", phrase(SAY_LIKE_MONITOR), (int)(mode->refresh_rate + 0.5f));
    return text;
}

static void draw_display(void)
{
    static const phrase_t huds[SETTING_HUDS] = {SAY_OFF, SAY_HUD_FPS, SAY_HUD_DETAILS}, windows[DISPLAYS] = {SAY_FRAMELESS, SAY_IN_WINDOW, SAY_IN_FULLSCREEN};
    if (HAS_DOCK)
        draw_mac_display();
    else if (toggle(SAY_GAME_DISPLAY, &settings.fullscreen, SAY_BORDERLESS, SAY_IN_WINDOW))
        controls_save();
    if (!HAS_DOCK && wanted(SAY_GAME_DISPLAY))
        paragraph(phrase(SAY_GAME_DISPLAY_WHAT));
    if (toggle(SAY_SHAPE, &settings.old_shape, SAY_OLD_SHAPE, SAY_AUTOMATIC))
        controls_save();
    if (wanted(SAY_SHAPE))
        paragraph(phrase(settings.old_shape ? SAY_SHAPE_WHAT : SAY_SHAPE_WIDE));
    if (*query || (!settings.fullscreen && !settings.old_shape))
        draw_window_size();
    setting(SAY_FRAME_RATE, &settings.rate, SETTING_RATES, rate_name());
    if (settings.rate != RATE_MONITOR && toggle(SAY_VSYNC, &settings.vsync, SAY_ON, SAY_OFF))
        controls_save();
    setting(SAY_SHOW_RATE, &settings.hud, SETTING_HUDS, phrase(huds[settings.hud]));
    int step = choice(SAY_LAUNCHER_DISPLAY, phrase(windows[preferences.display]));
    if (step) {
        preferences.display = (preferences.display + step + DISPLAYS) % DISPLAYS;
        action = MENU_WINDOW;
    }
    draw_reset(GROUP_DISPLAY);
}

static void draw_sound(void)
{
    bool music = slider(SAY_MUSIC, &settings.music, 0), effects = slider(SAY_EFFECTS, &settings.effects, 0);
    if (music || effects)
        controls_save();
    draw_reset(GROUP_SOUND);
}

static void draw_cell(int id, float middle, const char *picture, const char *text, bool button)
{
    float y = top + BIND_ROW / 2.0f, warm = id ? ui_warmth(id) : 0.0f;
    if (id && waiting == id)
        draw_text(FONT_TEXT, 19.0f, middle, y + 6.5f, ALIGN_CENTER, parts_white, phrase(button ? SAY_PRESS_BUTTON : SAY_PRESS_KEY));
    else if (picture)
        draw_prompt(picture, middle, y, 34.0f + 4.0f * warm, id ? 1.0f : 0.62f);
    else if (text)
        draw_fitting(FONT_BOLD, 18.0f, middle, y + 6.0f, CELL, ALIGN_CENTER, parts_white, text);
    if (waiting != id)
        parts_mark(middle - 31.0f, y + 15.0f, 62.0f, 10.0f, warm, 1.0f);
}

static void wait_for(int id)
{
    waiting = id;
    waited = 0.0f;
    released = false;
}

static void draw_binding(int number)
{
    const binding_t *binding = &bindings[number];
    char picture[40];
    if (!wanted(binding->name))
        return;
    if (binding->name == SAY_NEXT_FILTER && !settings.try_effects) {
        draw_text(FONT_TEXT, TEXT_SIZE, LEFT, top + BIND_ROW / 2.0f + 7.6f, ALIGN_LEFT, draw_color("#7d89a6", 1.0f), phrase(binding->name));
        draw_text(FONT_TEXT, 19.0f, KEY_MIDDLE, top + BIND_ROW / 2.0f + 6.5f, ALIGN_CENTER, draw_color("#7d89a6", 1.0f), phrase(SAY_LATER));
        top += BIND_ROW;
        return;
    }
    const SDL_FRect keys = {KEY_MIDDLE - CELL / 2.0f, top + 2.0f, CELL, BIND_ROW - 4.0f}, buttons = {BUTTON_MIDDLE - CELL / 2.0f, top + 2.0f, CELL, BIND_ROW - 4.0f};
    const float warm = SDL_max(binding->key ? ui_warmth(FIRST_KEY + number) : 0.0f, binding->button ? ui_warmth(FIRST_BUTTON + number) : 0.0f);
    parts_mark(LEFT + SLIDE * warm - 6.0f, top + BIND_ROW / 2.0f + 11.0f, draw_text_width(FONT_TEXT, TEXT_SIZE, phrase(binding->name)) + 28.0f, 10.0f, warm, 1.0f);
    draw_text(FONT_TEXT, TEXT_SIZE, LEFT + SLIDE * warm, top + BIND_ROW / 2.0f + 7.6f, ALIGN_LEFT, draw_mix(parts_text, parts_white, warm), phrase(binding->name));
    if (binding->key) {
        const char *name = controls_key_picture(binding->key);
        bool other = !strcmp(name, "other");
        SDL_snprintf(picture, sizeof picture, "key_%s", name);
        if (ui_cell(FIRST_KEY + number, keys, 1) && !waiting)
            wait_for(FIRST_KEY + number);
        draw_cell(FIRST_KEY + number, KEY_MIDDLE, other ? NULL : picture, controls_key_name(binding->key), false);
    } else if (binding->shown_key) {
        draw_cell(0, KEY_MIDDLE, binding->shown_key, NULL, false);
    }
    const char *button = binding->button ? controls_button_name(binding->button) : binding->shown_button;
    SDL_snprintf(picture, sizeof picture, "%s_%s", gamepad_family(), button ? button : "");
    if (binding->button && ui_cell(FIRST_BUTTON + number, buttons, 2) && !waiting)
        wait_for(FIRST_BUTTON + number);
    draw_cell(binding->button ? FIRST_BUTTON + number : 0, BUTTON_MIDDLE, button && button[0] ? picture : NULL, NOTHING, true);
    top += BIND_ROW;
}

static void take_binding(float seconds)
{
    bool button = waiting >= FIRST_BUTTON;
    const binding_t *binding = waiting ? &bindings[waiting - (button ? FIRST_BUTTON : FIRST_KEY)] : NULL;
    int pad = gamepad_pressed_input();
    if (!binding)
        return;
    waited += seconds;
    if (!pad && !input.key)
        released = true;
    if (input.key == SDL_SCANCODE_ESCAPE || waited > WAIT_TIME) {
        waiting = 0;
    } else if (released && waited > WAIT_LEAST && (button ? pad != 0 : input.key != 0)) {
        controls_change(button ? binding->button : binding->key, button ? 0 : input.key, button ? pad : 0);
        log_line("%s changed", button ? binding->button : binding->key);
        waiting = 0;
    }
    input.confirm = input.clicked = input.back = input.previous = input.next = false;
    input.x = input.y = 0;
}

static void draw_controls(void)
{
    bool modern = !settings.classic, change = toggle(SAY_WALKING, &modern, SAY_MODERN, SAY_ORIGINAL);
    if (change) {
        settings.classic = !modern;
        settings.controls_chosen = true;
    }
    change |= slider(SAY_CAMERA_SPEED, &settings.camera_speed, 1);
    change |= slider(SAY_MOUSE_SPEED, &settings.mouse_speed, 1);
    if (HAS_DOCK || gamepad_has_touchpads())
        change |= slider(SAY_SWIPE_SPEED, &settings.swipe_speed, 1);
    static const phrase_t returns[SETTING_RETURNS] = {SAY_RETURN_SOON, SAY_RETURN_LATER, SAY_RETURN_NEVER};
    int later = choice(SAY_CAMERA_RETURN, phrase(returns[settings.camera_return]));
    if (later) {
        settings.camera_return = (settings.camera_return + later + SETTING_RETURNS) % SETTING_RETURNS;
        change = true;
    }
    change |= toggle(SAY_INVERT, &settings.invert_camera, SAY_ON, SAY_OFF);
    change |= toggle(SAY_SWAP, &settings.swap_sticks, SAY_ON, SAY_OFF);
    if (settings.swap_sticks)
        paragraph(phrase(SAY_SWAP_WHAT));
    static const phrase_t zones[DEAD_ZONES] = {SAY_DEAD_NORMAL, SAY_DEAD_LARGE, SAY_DEAD_SMALL};
    change |= setting(SAY_DEAD_ZONE, &settings.dead_zone, DEAD_ZONES, phrase(zones[settings.dead_zone]));
    paragraph(phrase(SAY_DEAD_ZONE_WHAT));
    change |= toggle(SAY_VIBRATION, &gamepad_vibration, SAY_ON, SAY_OFF);
    static const char *const looks[LOOKS] = {NULL, "Xbox", "PlayStation", "Switch", "Steam"};
    int turn = choice(SAY_BUTTON_LOOK, settings.look == LOOK_AUTOMATIC ? phrase(SAY_AUTOMATIC) : looks[settings.look]);
    if (turn) {
        settings.look = (settings.look + turn + LOOKS) % LOOKS;
        change = true;
    }
    if (toggle(SAY_BUTTON_PICTURES, &settings.white_buttons, SAY_WHITE, SAY_COLORED)) {
        change = true;
        draw_forget_prompts();
    }
    if (change)
        controls_save();
    draw_reset(GROUP_CONTROLS);
    gap(22.0f);
    if (!*query) {
        draw_text(FONT_BOLD, 19.0f, KEY_MIDDLE, top + 18.0f, ALIGN_CENTER, parts_quiet, phrase(SAY_KEY));
        draw_text(FONT_BOLD, 19.0f, BUTTON_MIDDLE, top + 18.0f, ALIGN_CENTER, parts_quiet, phrase(SAY_CONTROLLER));
    }
    gap(30.0f);
    for (int i = 0; i < (int)SDL_arraysize(bindings); i++)
        draw_binding(i);
}

static void draw_collection(void)
{
    const float left = LEFT + 300.0f, size = 48.0f, step = 53.0f;
    float start = top, end = top;
    bool any = false;
    for (int i = 0; i < GAMES; i++)
        any |= artworks[i].shown;
    if (!any) {
        paragraph(phrase(SAY_EXTRAS_LATER));
        return;
    }
    if (artwork_map.id)
        draw_picture(&artwork_map, (SDL_FRect){LEFT, start + 4.0f, 264.0f, 528.0f}, parts_white);
    for (int i = 0; i < GAMES; i++) {
        const artwork_t *art = &artworks[i];
        if (!art->shown)
            continue;
        draw_text(FONT_BOLD, 21.0f, left, end + 22.0f, ALIGN_LEFT, parts_white, games[i].name);
        for (int k = 0; k < art->medal_count; k++)
            draw_picture(&art->medals[k], (SDL_FRect){left + (float)(k % 9) * step, end + 32.0f + (float)(k / 9) * step, size, size}, parts_white);
        end += 32.0f + (float)((art->medal_count + 8) / 9) * step + 12.0f;
    }
    top = SDL_max(end, start + 532.0f);
}

static void open_place(const char *path)
{
    char url[640];
    SDL_snprintf(url, sizeof url, "file:///%s", path);
    if (!window_show_outside(url))
        log_line("%s does not open: %s", path, SDL_GetError());
}

static void draw_about(void)
{
    static const phrase_t parts[] = {SAY_FAN_PROJECT, SAY_OWN_COPY, SAY_LICENCE, SAY_THANKS, SAY_MATERIAL};
    char text[64];
    if (link(SAY_SETTINGS_FOLDER))
        open_place(games_settings_folder());
    if (link(SAY_CRASH_REPORTS))
        open_inside(games_settings_folder(), CRASH_FOLDER);
    if (link(SAY_OPEN_LOG))
        open_place(options.log);
    for (size_t i = 0; i < SDL_arraysize(parts); i++)
        paragraph(phrase(parts[i]));
    SDL_snprintf(text, sizeof text, phrase(SAY_VERSION), SR_VERSION);
    paragraph(text);
}

static void draw_pack_choice(const char *folder)
{
    static char names[PACKS][PACK_NAME];
    int count = packs_find(folder, names), now = 0;
    for (int i = 0; i < count; i++)
        if (!SDL_strcasecmp(names[i], settings.pack))
            now = i + 1;
    int step = choice(SAY_PACK, now ? names[now - 1] : phrase(SAY_NO_PACK));
    if (!step)
        return;
    now = (now + step + count + 1) % (count + 1);
    SDL_strlcpy(settings.pack, now ? names[now - 1] : "", sizeof settings.pack);
    controls_save();
}

static int model;

static const char *time_left(int seconds)
{
    static char text[48];
    if (seconds < 60)
        return phrase(SAY_LESS_THAN_MINUTE);
    SDL_snprintf(text, sizeof text, phrase(SAY_MINUTES), (seconds + 30) / 60);
    return text;
}

static void draw_maker_step(const char *folder)
{
    static const phrase_t problems[] = {
        [MAKER_NO_NET] = SAY_NO_NET, [MAKER_NO_CARD] = SAY_NO_CARD, [MAKER_WRONG_PICTURE] = SAY_WRONG_PICTURE, [MAKER_NO_SPACE] = SAY_NO_SPACE,
        [MAKER_NOT_WRITTEN] = SAY_NOT_WRITTEN, [MAKER_NO_TEXTURES] = SAY_NO_TEXTURES, [MAKER_BROKE_OFF] = SAY_STOPPED_EARLY,
    };
    static int asked = -1, missing;
    char text[96] = "";
    maker_report_t report;
    maker_state_t state = maker_state(&report);
    bool rests = state == MAKER_IDLE || state >= MAKER_DONE, second = state == MAKER_READY || state == MAKER_WORKING;
    if (rests && asked != model)
        missing = maker_megabytes_missing(asked = model);
    if (rests && missing)
        SDL_snprintf(text, sizeof text, phrase(SAY_LOADS), missing);
    else if (state == MAKER_LOADING)
        SDL_snprintf(text, sizeof text, phrase(SAY_LOADING), SDL_min(report.done, report.all), report.all);
    else if (state == MAKER_TESTING)
        SDL_strlcpy(text, phrase(SAY_TESTING), sizeof text);
    else if (state == MAKER_READY)
        SDL_snprintf(text, sizeof text, phrase(SAY_AHEAD), report.all);
    else if (state == MAKER_WORKING)
        SDL_snprintf(text, sizeof text, phrase(SAY_WORKING), report.done, report.all);
    bool pressed = act(second ? SAY_START : SAY_TEST, text);
    if (pressed && rests) {
        maker_test(model, folder);
        asked = -1;
    } else if (pressed && state == MAKER_READY) {
        SDL_strlcpy(settings.pack, maker_models[model].name, sizeof settings.pack);
        controls_save();
        maker_start();
    }
    if (maker_is_busy() && link(SAY_CANCEL_WORK))
        maker_stop();
    if (state == MAKER_WORKING && report.done) {
        SDL_snprintf(text, sizeof text, phrase(SAY_LEFT_TIME), time_left(report.seconds));
        paragraph(text);
    } else if (state >= MAKER_DONE) {
        paragraph(phrase(state == MAKER_DONE ? SAY_PACK_READY : state == MAKER_STOPPED ? SAY_CANCELLED : problems[report.problem]));
    }
}

static void draw_model(void)
{
    static const phrase_t about[MAKER_MODELS] = {SAY_ABOUT_ULTRASHARP, SAY_ABOUT_REMACRI, SAY_ABOUT_NOMOS, SAY_ABOUT_REALESRGAN};
    char text[256], from[128];
    int step = choice(SAY_MODEL, maker_models[model].name);
    if (step && !maker_is_busy()) {
        model = (model + step + MAKER_MODELS) % MAKER_MODELS;
        maker_forget();
    }
    const maker_model_t *chosen = &maker_models[model];
    SDL_snprintf(from, sizeof from, phrase(SAY_MODEL_FROM), chosen->name, chosen->author, chosen->licence);
    SDL_snprintf(text, sizeof text, "%s %s %s", phrase(about[model]), from, chosen->for_everything ? "" : phrase(SAY_NOT_SOLD));
    paragraph(text);
    gap(8.0f);
}

static void draw_pack_files(const char *folder)
{
    static char counted[700];
    static double megabytes;
    static int count, result;
    static Uint64 asked;
    char path[700], size[32], text[96];
    if (!*settings.pack) {
        *counted = '\0';
        if (result)
            paragraph(phrase(result > 0 ? SAY_DELETED : SAY_NOT_DELETED));
        return;
    }
    SDL_snprintf(path, sizeof path, "%s/%s/%s", folder, TEXTURE_PACKS, settings.pack);
    if (strcmp(path, counted)) {
        count = pack_files_count(path, &megabytes);
        SDL_strlcpy(counted, path, sizeof counted);
        asked = 0;
        result = 0;
    }
    if (maker_is_busy()) {
        *counted = '\0';
        return;
    }
    SDL_snprintf(size, sizeof size, megabytes < 1000.0 ? "%.0f MB" : "%.1f GB", megabytes < 1000.0 ? megabytes : megabytes / 1024.0);
    SDL_snprintf(text, sizeof text, phrase(SAY_PACK_SIZE), count, size);
    bool sure = asked && SDL_GetTicks() - asked < ASK_TIME, pressed = act(sure ? SAY_DELETE_REALLY : SAY_DELETE_PACK, text);
    if (result < 0)
        paragraph(phrase(SAY_NOT_DELETED));
    if (!pressed)
        return;
    asked = sure ? 0 : SDL_GetTicks();
    if (!sure)
        return;
    result = pack_files_delete(path, false) ? 1 : -1;
    if (result > 0) {
        *settings.pack = '\0';
        controls_save();
    }
}

static bool dialog_open;
static SDL_AtomicInt picked_ready;
static char picked[ADD_FILES][1024];

static void SDLCALL take_picked(void *data, const char *const *files, int filter)
{
    (void)data;
    (void)filter;
    dialog_open = false;
    if (!files)
        log_line("the file window does not open: %s", SDL_GetError());
    int count = 0;
    for (; files && files[count] && count < ADD_FILES; count++)
        SDL_strlcpy(picked[count], files[count], sizeof picked[count]);
    SDL_SetAtomicInt(&picked_ready, count);
}

void book_add_pack(const char *const *files, int count)
{
    if (count && games[preferences.game].state != GAME_MISSING)
        pack_add_start(files, count, preferences.game);
}

void book_add_dropped(const char *const *files, int count)
{
    menu_open(PAGE_SETTINGS);
    end_search();
    show_tab(TAB_MODS);
    ui_activate(LIST_ROWS);
    book_add_pack(files, count);
}

static void draw_pack_adding(void)
{
    static SDL_DialogFileFilter filter = {"TexMod (TPF), ZIP", "tpf;zip"};
    static bool working;
    char text[192];
    add_report_t report;
    const char *files[ADD_FILES];
    int count = SDL_SetAtomicInt(&picked_ready, 0);
    for (int i = 0; i < count; i++)
        files[i] = picked[i];
    book_add_pack(files, count);
    add_state_t state = pack_add_state(&report);
    if (state == ADD_WORKING) {
        working = true;
        SDL_snprintf(text, sizeof text, phrase(SAY_ADD_WORKS), report.taken);
        act(SAY_ADD_ZIP, text);
        return;
    }
    if (working && state == ADD_DONE && report.taken) {
        SDL_strlcpy(settings.pack, report.name, sizeof settings.pack);
        controls_save();
    }
    if (working)
        mod_list_forget();
    working = false;
    if (link(SAY_ADD_ZIP) && !dialog_open && !options.seconds) {
        dialog_open = true;
        SDL_ShowOpenFileDialog(take_picked, NULL, SDL_GL_GetCurrentWindow(), &filter, 1, NULL, true);
    }
    if (link(SAY_ADD_FOLDER) && !dialog_open && !options.seconds) {
        dialog_open = true;
        SDL_ShowOpenFolderDialog(take_picked, NULL, SDL_GL_GetCurrentWindow(), NULL, false);
    }
    if (state == ADD_DONE) {
        if (report.files) {
            SDL_snprintf(text, sizeof text, phrase(SAY_MOD_ADDED), report.name, report.files);
            paragraph(text);
        }
        if (report.taken) {
            SDL_snprintf(text, sizeof text, phrase(SAY_ADD_DONE), report.name, report.taken);
            paragraph(text);
        }
        if (report.game != preferences.game && (report.files || report.taken)) {
            SDL_snprintf(text, sizeof text, phrase(SAY_ADDED_TO), phrase(SAY_AUTUMN + report.game));
            paragraph(text);
        }
        if (report.unknown) {
            SDL_snprintf(text, sizeof text, phrase(SAY_ADD_UNKNOWN), report.unknown);
            paragraph(text);
        }
        if (report.looks) {
            SDL_snprintf(text, sizeof text, phrase(HAS_RESHADE ? SAY_LOOK_ADDED : SAY_RESHADE_WINDOWS), report.looks);
            paragraph(text);
        }
    } else if (state != ADD_NOTHING) {
        paragraph(phrase(state == ADD_FOREIGN ? SAY_ADD_FOREIGN : SAY_ADD_FAILED));
    }
}

static void draw_pack_credit(const char *folder)
{
    static char shown[PACK_NAME], from[600], note[128];
    char text[192];
    if (strcmp(shown, settings.pack) || strcmp(from, folder)) {
        char path[700];
        SDL_strlcpy(shown, settings.pack, sizeof shown);
        SDL_strlcpy(from, folder, sizeof from);
        SDL_snprintf(path, sizeof path, "%s/" TEXTURE_PACKS "/%s", folder, settings.pack);
        *note = 0;
        if (*settings.pack)
            pack_add_note(path, note, sizeof note);
    }
    if (!*note)
        return;
    SDL_snprintf(text, sizeof text, phrase(SAY_PACK_BY), note);
    paragraph(text);
    gap(8.0f);
}

static bool mod_row(const char *name, const mod_t *mod, bool *pressed)
{
    int id = row_id++;
    bool mouse = input.device == DEVICE_MOUSE;
    *pressed = ui_item(id, (SDL_FRect){LEFT - 8.0f, top, WIDTH + 16.0f, ROW});
    bool changed = ui_change(id) || (*pressed && mouse && (over_arrow(false) || over_arrow(true)));
    if (changed)
        *pressed = false;
    for (int i = 0; i < 2; i++)
        parts_arrow(LEFT + WIDTH - (i ? ARROW : VALUE_WIDTH * 2.0f - ARROW) / 2.0f, top + ROW / 2.0f, i == 1, mouse && ui_pointed(id) && over_arrow(i == 1) ? 1.0f : 0.62f + 0.3f * ui_warmth(id));
    name_row(id, name);
    draw_text(FONT_BOLD, TEXT_SIZE, LEFT + WIDTH - VALUE_WIDTH / 2.0f, top + ROW / 2.0f + 7.6f, ALIGN_CENTER, mod->state == MOD_ON ? parts_white : parts_quiet, phrase(mod->state == MOD_ON ? SAY_ON : SAY_OFF));
    top += ROW;
    return changed;
}

static void draw_mod_facts(int number, const mod_t *mod)
{
    char text[256];
    mod_facts_t facts = mod_list_facts(number);
    if (mod->state == MOD_BROKEN)
        paragraph(phrase(SAY_MOD_BROKEN));
    int used = SDL_snprintf(text, sizeof text, phrase(facts.files == 1 ? SAY_MOD_ONE_FILE : SAY_MOD_FILES), facts.files);
    if (facts.covered)
        SDL_snprintf(text + used, sizeof text - (size_t)used, phrase(facts.files == 1 ? SAY_MOD_COVERED_ONE : SAY_MOD_COVERED), facts.covered_by, facts.covered);
    paragraph(text);
}

static void draw_mods(const char *folder)
{
    static int open = -1, result;
    static Uint64 asked;
    static char opened[MOD_NAME];
    char text[96];
    int count;
    const mod_t *mods = mod_list(folder, &count);
    if (*query)
        return;
    SDL_snprintf(text, sizeof text, phrase(SAY_MODS_THERE), phrase(SAY_AUTUMN + preferences.game));
    heading_of(text);
    if (!count)
        paragraph(phrase(SAY_NO_MODS));
    if (open >= count || (open >= 0 && strcmp(opened, mods[open].name)))
        open = -1;
    for (int i = 0, first = row_id; i < count; i++) {
        bool pressed;
        if (mod_row(mods[i].name, &mods[i], &pressed)) {
            mod_list_switch(i);
        } else if (pressed) {
            open = open == i ? -1 : i;
            result = 0;
            asked = 0;
            SDL_strlcpy(opened, mods[i].name, sizeof opened);
            ui_follow(LIST_ROWS, first + i);
            return;
        }
        if (open != i)
            continue;
        inset = INSET;
        draw_mod_facts(i, &mods[i]);
        int step = act(SAY_MOD_UP, "") ? -1 : 0;
        if (act(SAY_MOD_DOWN, ""))
            step = 1;
        bool sure = asked && SDL_GetTicks() - asked < ASK_TIME, deletes = act(SAY_MOD_DELETE, sure ? phrase(SAY_DELETE_REALLY) : "");
        if (result < 0)
            paragraph(phrase(SAY_MOD_NOT_DELETED));
        inset = 0.0f;
        if (step && i + step >= 0 && i + step < count) {
            mod_list_move(i, step);
            open += step;
            ui_follow(LIST_ROWS, ui_focused(LIST_ROWS) + step);
            return;
        }
        if (deletes)
            asked = sure ? 0 : SDL_GetTicks();
        if (deletes && sure) {
            result = mod_list_delete(i) ? 1 : -1;
            open = result > 0 ? -1 : open;
            if (result > 0)
                ui_follow(LIST_ROWS, first);
            return;
        }
        gap(10.0f);
    }
    if (result > 0)
        paragraph(phrase(SAY_MOD_DELETED));
    if (count > 1)
        paragraph(phrase(SAY_MOD_ORDER));
}

static void draw_textures(void)
{
    const game_t *game = &games[preferences.game];
    char text[64];
    int whole, done;
    if (game->state == GAME_MISSING) {
        paragraph(phrase(SAY_NEEDS_DISC));
        return;
    }
    paragraph(phrase(SAY_MODS_WHAT));
    draw_pack_adding();
    draw_mods(game->folder);
    if (link(SAY_OPEN_MODS))
        open_inside(game->folder, MODS_FOLDER);
    done = game_files_saved(&whole);
    if (!whole && link(SAY_SAVE_GAME_FILES)) {
        game_files_save(game->folder);
        open_inside(game->folder, GAME_FILES_FOLDER);
    } else if (whole) {
        SDL_snprintf(text, sizeof text, phrase(SAY_SAVING), done, whole);
        act(SAY_SAVE_GAME_FILES, text);
    }
    paragraph(phrase(SAY_OWN_MODS));
    heading(SAY_PACKS);
    if (!*query)
        draw_pack_choice(game->folder);
    if (link(SAY_OPEN_PACKS)) {
        SDL_snprintf(text, sizeof text, "%s", TEXTURE_PACKS);
        open_inside(game->folder, text);
    }
    draw_pack_files(game->folder);
    done = textures_saved(&whole);
    if (!whole && link(SAY_SAVE_TEXTURES)) {
        textures_save_all(game->folder);
        open_inside(game->folder, TEXTURES_FOLDER);
    } else if (whole) {
        SDL_snprintf(text, sizeof text, phrase(SAY_SAVING), done, whole);
        act(SAY_SAVE_TEXTURES, text);
    }
    paragraph(phrase(SAY_OWN_PACKS));
    heading(SAY_AI_PART);
    if (!maker_exists()) {
        paragraph(phrase(SAY_AI_NOT_HERE));
        return;
    }
    draw_model();
    draw_maker_step(game->folder);
    paragraph(phrase(SAY_PACK_WHAT));
}

const char *book_first_pack(int number)
{
    static char names[PACKS][PACK_NAME];
    const game_t *game = &games[number];
    return game->state != GAME_MISSING && packs_find(game->folder, names) ? names[0] : "";
}

static const phrase_t strengths[STRENGTHS + 1] = {SAY_OFF, SAY_LIGHTLY, SAY_MIDDLE, SAY_STRONGLY, SAY_ULTRA, SAY_OWN_CHOICE};

static void save_effects(void)
{
    settings_use_style(STYLE_REMASTERED_PLUS, book_first_pack(preferences.game));
    controls_save();
}

static void draw_strength(void)
{
    bool plus = settings_style() == STYLE_REMASTERED_PLUS;
    if (!settings.try_effects) {
        closed_row(SAY_REMASTERED_PLUS);
        return;
    }
    if (!plus && !*query)
        return;
    int step = choice(SAY_STRENGTH, settings.own_effects ? phrase(strengths[settings_strength()]) : by_itself(phrase(strengths[settings_suggested()])));
    if (step) {
        settings_next_strength(step);
        save_effects();
    }
    if (act(SAY_TRIAL, phrase(!settings.own_effects && !settings.effects_found ? SAY_TRIAL_WAITS : SAY_TRIAL_NOW))) {
        settings.own_effects = false;
        settings.effects_found = settings.effects_lowered = 0;
        settings_follow_effects();
        save_effects();
    }
    if (wanted(SAY_TRIAL))
        paragraph(phrase(SAY_TRIAL_WHAT));
}

static void draw_style(void)
{
    static const struct {
        phrase_t name, what;
    } styles[STYLES] = {{SAY_ORIGINAL_NAME, SAY_ORIGINAL_WHAT}, {SAY_ORIGINAL_PLUS, SAY_ORIGINAL_PLUS_WHAT}, {SAY_REMASTERED, SAY_REMASTERED_WHAT}, {SAY_REMASTERED_PLUS, SAY_PLUS_WHAT}};
    const char *pack = book_first_pack(preferences.game);
    int step = choice(SAY_STYLE, phrase(styles[settings_style()].name));
    if (step) {
        settings_next_style(step, pack, settings.try_effects);
        controls_save();
    }
    paragraph(phrase(styles[settings_style()].what));
    if (!*pack)
        paragraph(phrase(SAY_NEEDS_PACK));
    gap(8.0f);
    draw_strength();
    if (*pack && (*query || settings_style() != STYLE_ORIGINAL)) {
        draw_pack_choice(games[preferences.game].folder);
        draw_pack_credit(games[preferences.game].folder);
    }
}

static void draw_looks(scene_look_t from, scene_look_t to)
{
    static const struct {
        phrase_t name, what;
    } scene[SCENE_LOOKS] = {{SAY_LIGHT, SAY_LIGHT_WHAT}, {SAY_SHADOWS, SAY_SHADOWS_WHAT}, {SAY_GRASS, SAY_GRASS_WHAT}, {SAY_WIND, SAY_WIND_WHAT}, {SAY_TRACKS, SAY_TRACKS_WHAT}, {SAY_SNOW, SAY_SNOW_WHAT}, {SAY_WATER, SAY_WATER_WHAT}, {SAY_LAMPS, SAY_LAMPS_WHAT}, {SAY_AIR, SAY_AIR_WHAT},
                            {SAY_BLOOM, SAY_BLOOM_WHAT}, {SAY_RAYS, SAY_RAYS_WHAT}, {SAY_VIGNETTE, SAY_VIGNETTE_WHAT}, {SAY_FOCUS, SAY_FOCUS_WHAT}};
    static const phrase_t grass[GRASSES] = {SAY_OFF, SAY_AS_BEFORE, SAY_LIGHTLY, SAY_MIDDLE, SAY_STRONGLY, SAY_ULTRA}, tracks[TRACKS] = {SAY_OFF, SAY_FADE, SAY_STAY};
    if (settings.try_effects && !*query && settings_style() != STYLE_REMASTERED_PLUS)
        return;
    for (int i = from; i <= (int)to; i++) {
        if (!settings.try_effects) {
            closed_row(scene[i].name);
            continue;
        }
        const phrase_t *levels = i == SCENE_GRASS ? grass : i == SCENE_TRACKS ? tracks : strengths;
        int step = settings_look_is_built((scene_look_t)i) ? choice(scene[i].name, phrase(levels[settings.scene[i]])) : 0;
        if (step) {
            settings_next_look((scene_look_t)i, step);
            save_effects();
        }
        if (wanted(scene[i].name))
            paragraph(phrase(scene[i].what));
    }
}

static void draw_weather(void)
{
    static const phrase_t filters[FILTERS] = {SAY_OFF, SAY_SEASON, SAY_NOSTALGIA}, rains[RAINS] = {SAY_OFF, SAY_LIGHTLY, SAY_MIDDLE, SAY_STRONG};
    heading(SAY_WEATHER_PART);
    if (!settings.try_effects) {
        closed_row(SAY_FILTER);
        closed_row(SAY_FILTER_STRENGTH);
        closed_row(SAY_RAIN);
        draw_looks(SCENE_BLOOM, SCENE_FOCUS);
        return;
    }
    setting(SAY_FILTER, &settings.filter, FILTERS, phrase(filters[settings.filter]));
    paragraph(phrase(SAY_FILTER_WHAT));
    if (settings.filter || *query)
        setting(SAY_FILTER_STRENGTH, &settings.filter_strength, FILTER_STRENGTHS, phrase(strengths[STRENGTH_LIGHT + settings.filter_strength]));
#ifdef _WIN32
    if (settings.filter && settings.reshade)
        paragraph(phrase(SAY_BOTH_FILTERS));
#endif
    setting(SAY_RAIN, &settings.rain, RAINS, phrase(rains[settings.rain]));
    paragraph(phrase(SAY_RAIN_WHAT));
    draw_looks(SCENE_BLOOM, SCENE_FOCUS);
}

static void draw_measuring(void)
{
    static bool shows;
    static Uint64 looked;
    if (!looked || SDL_GetTicks() - looked > RESULT_AGAIN) {
        shows = trial_page_can_show();
        looked = SDL_GetTicks();
    }
    if (shows && act(SAY_COMPARE_WAYS, phrase(SAY_COMPARE_OPEN)))
        trial_page_show();
    if (!trial_page_can_measure())
        return;
    if (act(SAY_MEASURE, phrase(SAY_MEASURE_NOW)))
        trial_page_measure();
    if (wanted(SAY_MEASURE))
        paragraph(phrase(SAY_MEASURE_ROW_WHAT));
}

static void draw_graphics_page(void)
{
    draw_style();
    if (*query || settings_style() != STYLE_ORIGINAL)
        draw_quality();
    draw_measuring();
    if (!HAS_DOCK)
        draw_graphics();
    if (settings_style() == STYLE_REMASTERED_PLUS || !settings.try_effects)
        heading(SAY_EACH);
    if (!settings.try_effects) {
        paragraph(phrase(SAY_EFFECTS_LATER));
        closed_row(SAY_STRENGTH);
    }
    draw_looks(SCENE_LIGHT, SCENE_AIR);
    draw_weather();
#ifdef _WIN32
    draw_reshade();
#endif
    draw_reset(GROUP_GRAPHICS);
}

static void draw_search(void)
{
    const SDL_FRect area = {TABS_LEFT, SEARCH_TOP, TABS_WIDTH, 44.0f};
    const float x = area.x + 14.0f, baseline = area.y + 29.6f;
    float warm = ui_warmth(SEARCH), wide = 0.0f;
    if (ui_item(SEARCH, area))
        ui_typing = true;
    else if (ui_typing && !ui_chosen(SEARCH))
        ui_typing = false;
    draw_box(area, draw_color("#54678f", ui_typing ? 1.0f : 0.45f + 0.4f * warm));
    draw_box((SDL_FRect){area.x + 2.0f, area.y + 2.0f, area.w - 4.0f, area.h - 4.0f}, draw_color("#0a0d18", 1.0f));
    if (*query)
        wide = draw_text(FONT_TEXT, TEXT_SIZE, x, baseline, ALIGN_LEFT, parts_white, query);
    else if (!ui_typing)
        draw_text(FONT_TEXT, TEXT_SIZE, x, baseline, ALIGN_LEFT, draw_color("#a3aec7", 1.0f), phrase(SAY_SEARCH_HINT));
    if (ui_typing && SDL_GetTicks() % 1000 < 600)
        draw_box((SDL_FRect){x + wide + 2.0f, area.y + 10.0f, 2.0f, 24.0f}, parts_white);
}

static bool enters;

static void draw_tabs(void)
{
    enters = false;
    static const phrase_t names[TABS] = {SAY_GRAPHICS_PAGE, SAY_DISPLAY_PAGE, SAY_SOUND, SAY_CONTROLS, SAY_GAME_PAGE, SAY_MODS, SAY_COLLECTION, SAY_ABOUT};
    static const icon_t icons[TABS] = {ICON_PICTURE, ICON_LOOKS, ICON_SOUND, ICON_CONTROLS, ICON_GENERAL, ICON_MODS, ICON_EXTRAS, ICON_ABOUT};
    const float text_left = TABS_LEFT + 42.0f, size = 26.0f, leave = TABS_TOP + TAB_STEP * TABS + 62.0f;
    draw_text(FONT_TITLE, TITLE_SIZE, TABS_LEFT, parts_baseline(TITLE_TOP, TITLE_LINE, TITLE_SIZE), ALIGN_LEFT, parts_white, phrase(SAY_SETTINGS));
    ui_list(LIST_TABS, (SDL_FRect){0, 0, LEFT - 40.0f, STAGE_HEIGHT}, false);
    ui_list_end(0.0f);
    draw_search();
    for (int i = 0; i < TABS; i++) {
        float y = TABS_TOP + TAB_STEP * (float)i, width = draw_text_width(FONT_BOLD, size, phrase(names[i]));
        bool open = i == (int)tab && !*query;
        if (ui_item(FIRST_TAB + i, (SDL_FRect){TABS_LEFT - 8.0f, y, TABS_WIDTH, TAB_STEP})) {
            end_search();
            show_tab((tab_t)i);
            enters = input.device != DEVICE_MOUSE;
        }
        if (open)
            parts_mark(text_left - 6.0f, y + 37.0f, width + 32.0f, 11.0f, 1.0f, 0.5f + 0.5f * ui_warmth(FIRST_TAB + i));
        parts_icon(icons[i], TABS_LEFT - 1.0f, y + 9.0f, 31.0f, open || ui_pointed(FIRST_TAB + i) ? 1.0f : 0.72f);
        draw_text(FONT_BOLD, size, text_left, parts_baseline(y, TAB_STEP, size), ALIGN_LEFT, open || ui_pointed(FIRST_TAB + i) ? parts_white : parts_text, phrase(names[i]));
    }
    if (parts_back(LEAVE, (SDL_FPoint){TABS_LEFT, leave}, TABS_WIDTH, size, 34.0f))
        menu_open(PAGE_MAIN);
}

menu_action_t book_draw(float seconds)
{
    static void (*const pages[TABS])(void) = {draw_graphics_page, draw_display, draw_sound, draw_controls, draw_game_page, draw_textures, draw_collection, draw_about};
    static const phrase_t names[TABS] = {SAY_GRAPHICS_PAGE, SAY_DISPLAY_PAGE, SAY_SOUND, SAY_CONTROLS, SAY_GAME_PAGE, SAY_MODS, SAY_COLLECTION, SAY_ABOUT};
    const SDL_FRect view = {LEFT - 20.0f, VIEW_TOP, WIDTH + 48.0f, VIEW_HEIGHT};
    float part;
    action = MENU_NOTHING;
    if (!waiting)
        take_search();
    take_binding(seconds);
    draw_tabs();
    draw_text(FONT_TITLE, TITLE_SIZE, LEFT, parts_baseline(TITLE_TOP, TITLE_LINE, TITLE_SIZE), ALIGN_LEFT, parts_white, phrase(*query ? SAY_SEARCH : names[tab]));
    float offset = ui_list(LIST_ROWS, view, true);
    draw_clip(VIEW_TOP, VIEW_TOP + VIEW_HEIGHT, 16.0f, 18.0f);
    row_id = FIRST_ROW;
    top = VIEW_TOP + START - offset;
    if (*query) {
        for (int i = 0; i < TABS; i++)
            if (i != TAB_COLLECTION)
                pages[i]();
        if (row_id == FIRST_ROW && top == VIEW_TOP + START - offset)
            draw_text(FONT_TEXT, TEXT_SIZE, LEFT, top + 28.0f, ALIGN_LEFT, parts_text, phrase(SAY_NOTHING_FOUND));
    } else {
        pages[tab]();
    }
    float height = top + offset - VIEW_TOP + START;
    draw_clip(0, 0, 0, 0);
    ui_list_end(height);
    float at = ui_scrolled(LIST_ROWS, &part), track = VIEW_HEIGHT - 32.0f;
    if (at >= 0.0f)
        draw_box((SDL_FRect){LEFT + WIDTH + 18.0f, VIEW_TOP + 16.0f + track * (1.0f - part) * at, 3.0f, track * part}, draw_color("#54678f", 1.0f));
    if (ui_active() == LIST_TABS && (input.x > 0 || enters) && row_id > FIRST_ROW) {
        ui_activate(LIST_ROWS);
        input.x = 0;
    }
    return action;
}

void book_follow(void)
{
    int focused = ui_focused(LIST_TABS) - FIRST_TAB;
    if (ui_active() == LIST_TABS && focused >= 0 && focused < TABS && (focused != (int)tab || *query)) {
        end_search();
        show_tab((tab_t)focused);
    }
    if (ui_active() == LIST_ROWS && input.x < 0) {
        ui_activate(LIST_TABS);
        input.x = 0;
    }
}
