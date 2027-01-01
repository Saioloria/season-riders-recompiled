#include "column.h"

#include <string.h>

#include "artwork.h"
#include "crash.h"
#include "games.h"
#include "log.h"
#include "options.h"
#include "mod_list.h"
#include "old_saves.h"
#include "parts.h"
#include "phrases.h"
#include "preferences.h"
#include "saves.h"
#include "pack_maker.h"
#include "spacing.h"
#include "ui.h"
#include "updates.h"
#include "work.h"
#include "window.h"

#define TITLE_TOP 212.0f
#define TITLE_SIZE 46.0f
#define TITLE_LINE 52.0f
#define LIST_TOP 288.0f
#define TEXT_TOP 276.0f
#define READ_SIZE 18.0f
#define SIZE 31.0f
#define LINE 36.0f
#define STEP 50.0f
#define TIGHT_STEP 45.0f
#define ICON_SPACE 42.0f
#define SMALL_SIZE 24.0f
#define SMALL_LINE 28.0f
#define SMALL_STEP 40.0f
#define SAVE_SIZE 25.0f
#define SAVE_LINE 27.0f
#define SAVE_STEP 66.0f
#define SAVES_SHOWN 3
#define FIRST_SAVE 200
#define MOST_FILES 16
#define HALF_GAP 12.0f

static const SDL_FRect everything = {0, 0, STAGE_WIDTH, STAGE_HEIGHT};
static drive_t drives[DRIVES];
static int drive_count;
static SDL_AtomicInt picked_ready;
static char picked[1024];
static bool dialog_open;
static SDL_AtomicInt import_ready, export_ready;
static char imported[MOST_FILES][1024], exported[1024];

void column_look_for_drives(void)
{
    drive_count = work_drives(drives);
}

static void SDLCALL take_picked(void *data, const char *const *files, int filter)
{
    (void)data;
    (void)filter;
    dialog_open = false;
    if (!files || !files[0]) {
        if (!files)
            log_line("the file window does not open: %s", SDL_GetError());
        return;
    }
    SDL_strlcpy(picked, files[0], sizeof picked);
    SDL_SetAtomicInt(&picked_ready, 1);
}

static void SDLCALL take_import(void *data, const char *const *files, int filter)
{
    int count = 0;
    (void)data;
    (void)filter;
    dialog_open = false;
    if (!files)
        log_line("the file window does not open: %s", SDL_GetError());
    for (; files && files[count] && count < MOST_FILES; count++)
        SDL_strlcpy(imported[count], files[count], sizeof imported[count]);
    SDL_SetAtomicInt(&import_ready, count);
}

static void SDLCALL take_export(void *data, const char *const *files, int filter)
{
    (void)data;
    (void)filter;
    dialog_open = false;
    if (!files)
        log_line("the file window does not open: %s", SDL_GetError());
    if (!files || !files[0])
        return;
    SDL_strlcpy(exported, files[0], sizeof exported);
    SDL_SetAtomicInt(&export_ready, 1);
}

static bool reads(int game)
{
    return work.state == WORK_RUNNING && work.game == game;
}

static void title(const char *text)
{
    draw_fitting(FONT_TITLE, TITLE_SIZE, COLUMN_LEFT, parts_baseline(TITLE_TOP, TITLE_LINE, TITLE_SIZE), COLUMN_WIDTH + 8.0f, ALIGN_LEFT, parts_white, text);
}

static float paragraph(phrase_t text, const char *name)
{
    char line[256];
    SDL_snprintf(line, sizeof line, phrase(text), name);
    return TEXT_TOP + draw_paragraph(FONT_TEXT, READ_SIZE, COLUMN_LEFT, parts_baseline(TEXT_TOP, READ_SIZE * LINE_HEIGHT, READ_SIZE), COLUMN_WIDTH, READ_SIZE * LINE_HEIGHT, parts_quiet, line) + 14.0f;
}

static bool entry(int id, float *top, phrase_t text)
{
    bool pressed = parts_entry(id, (SDL_FPoint){COLUMN_LEFT, *top}, COLUMN_WIDTH, SIZE, LINE, phrase(text), NULL);
    *top += STEP;
    return pressed;
}

static bool small_entry(int id, float *top, const char *text)
{
    bool pressed = parts_entry(id, (SDL_FPoint){COLUMN_LEFT, *top}, COLUMN_WIDTH, SMALL_SIZE, SMALL_LINE, text, NULL);
    *top += SMALL_STEP;
    return pressed;
}

static bool half_entry(int id, float top, bool right, const char *text)
{
    const float width = (COLUMN_WIDTH - HALF_GAP) * 0.5f;
    return parts_entry(id, (SDL_FPoint){COLUMN_LEFT + (right ? width + HALF_GAP : 0.0f), top}, width, SMALL_SIZE, SMALL_LINE, text, NULL);
}

static bool back_entry(float top, bool small)
{
    return parts_back(ENTRY_BACK, (SDL_FPoint){COLUMN_LEFT, top}, COLUMN_WIDTH, small ? SMALL_SIZE : SIZE, small ? SMALL_LINE : LINE);
}

static float step = STEP;

static bool icon_entry(int id, float *top, icon_t icon, const char *text, const char *note)
{
    SDL_FPoint at = {COLUMN_LEFT + ICON_SPACE, *top};
    parts_icon(icon, COLUMN_LEFT - 3.0f, *top + 9.0f, 32.0f, 0.78f + 0.22f * ui_warmth(id));
    bool pressed = parts_entry(id, at, COLUMN_WIDTH - ICON_SPACE, SIZE, LINE, text, note ? " " : NULL);
    if (note)
        draw_fitting(FONT_TEXT, 17.0f, at.x, parts_baseline(*top + 52.0f, 21.0f, 17.0f), COLUMN_WIDTH - ICON_SPACE, ALIGN_LEFT, parts_quiet, note);
    *top += note ? 32.0f + step : step;
    return pressed;
}

static menu_action_t first_entry(const game_t *game, int number, float *top, int *row)
{
    char text[64], note[192];
    if (reads(number)) {
        SDL_snprintf(text, sizeof text, "%d %%", (int)(work_progress() * 100.0f));
        if (icon_entry(ENTRY_FIRST, top, ICON_DISC, text, phrase((phrase_t)(SAY_STEP_READ + work.step))))
            menu_open(PAGE_DISC);
    } else if (game->state == GAME_MISSING) {
        if (icon_entry(ENTRY_FIRST, top, ICON_DISC, phrase(SAY_LOAD_DISC), phrase(SAY_NOT_HERE)))
            menu_open(PAGE_DISC);
    } else if (game->state == GAME_READ) {
        const float left = COLUMN_LEFT + ICON_SPACE;
        parts_icon(ICON_PLAY, COLUMN_LEFT - 3.0f, *top + 9.0f, 32.0f, 0.35f);
        draw_text(FONT_BOLD, SIZE, left, parts_baseline(*top + 7.0f, LINE, SIZE), ALIGN_LEFT, parts_quiet, phrase(games_waits(number) ? SAY_WAITS : SAY_NOT_PLAYABLE));
        draw_fitting(FONT_TEXT, 17.0f, left, parts_baseline(*top + 52.0f, 21.0f, 17.0f), COLUMN_WIDTH - ICON_SPACE, ALIGN_LEFT, parts_quiet,
                     phrase(games_waits(number) ? SAY_WAITS_WHY : SAY_NOT_PLAYABLE_WHY));
        *top += 82.0f;
    } else {
        const save_t *save = game->saves;
        SDL_snprintf(note, sizeof note, phrase(game->save_count ? SAY_CONTINUE : SAY_NEW_GAME), save->name, game->save_count ? phrases_date(save->time) : "");
        *row = game->save_count ? 0 : -1;
        return icon_entry(ENTRY_FIRST, top, ICON_PLAY, phrase(SAY_RIDE), note) ? MENU_PLAY : MENU_NOTHING;
    }
    return MENU_NOTHING;
}

static menu_action_t draw_update(float *top)
{
    const offer_t *offer = updates_offer();
    update_state_t state = updates_state();
    char text[64], note[160];
    if (state < UPDATE_OFFERED)
        return MENU_NOTHING;
    if (state == UPDATE_READY)
        return MENU_UPDATE;
    SDL_strlcpy(text, phrase(SAY_UPDATE_NOW), sizeof text);
    if (state == UPDATE_LOADING) {
        SDL_snprintf(text, sizeof text, "%d %%", (int)(updates_part() * 100.0f));
        SDL_strlcpy(note, phrase(SAY_UPDATE_LOADS), sizeof note);
    } else if (state == UPDATE_FAILED) {
        SDL_strlcpy(note, phrase(SAY_UPDATE_FAILED), sizeof note);
    } else if (!strncmp(offer->version, "nightly", 7)) {
        SDL_snprintf(note, sizeof note, phrase(SAY_UPDATE_NIGHTLY), phrases_date(offer->time * SDL_NS_PER_SECOND));
    } else {
        SDL_snprintf(note, sizeof note, phrase(SAY_UPDATE_STABLE), offer->version);
    }
    if (!icon_entry(ENTRY_UPDATE, top, ICON_DOWNLOAD, text, note))
        return MENU_NOTHING;
    if (state == UPDATE_LOADING)
        updates_cancel();
    else if (work.state == WORK_RUNNING || maker_state(NULL) == MAKER_WORKING)
        menu_say(phrase(SAY_UPDATE_BUSY), "");
    else
        updates_start();
    return MENU_NOTHING;
}

static const char *old_text(int number, phrase_t one, phrase_t many)
{
    static char text[96];
    int count = old_saves_found(number);
    SDL_snprintf(text, sizeof text, phrase(count > 1 ? many : one), count);
    return text;
}

static menu_action_t draw_main(const game_t *game, int number, int *row)
{
    float top = LIST_TOP;
    title(game->name);
    step = game->save_count && updates_state() >= UPDATE_OFFERED ? TIGHT_STEP : STEP;
    menu_action_t action = first_entry(game, number, &top, row);
    if (game->state == GAME_PLAYABLE && game->save_count && !reads(number) && icon_entry(ENTRY_NEW, &top, ICON_PLUS, phrase(SAY_NEW), NULL)) {
        *row = ROW_NEW;
        action = MENU_PLAY;
    }
    menu_action_t update = draw_update(&top);
    const bool old = !game->save_count && old_saves_found(number);
    if (icon_entry(ENTRY_SAVES, &top, ICON_SAVES, phrase(SAY_SAVES), old ? old_text(number, SAY_OLD_FOUND_ONE, SAY_OLD_FOUND) : NULL))
        menu_open(PAGE_SAVES);
    if (game->state != GAME_MISSING && icon_entry(ENTRY_DISC, &top, ICON_DISC, phrase(SAY_DISC), NULL))
        menu_open(PAGE_DISC);
    if (icon_entry(ENTRY_SETTINGS, &top, ICON_SETTINGS, phrase(SAY_SETTINGS), preferences.original ? phrase(SAY_ORIGINAL_ON) : NULL))
        menu_open(PAGE_SETTINGS);
    if (icon_entry(ENTRY_QUIT, &top, ICON_QUIT, phrase(SAY_QUIT), NULL))
        menu_open(PAGE_QUIT);
    step = STEP;
    return action ? action : update;
}

static void draw_bar(list_t list, float x, float top, float height)
{
    float part, at = ui_scrolled(list, &part);
    if (at >= 0.0f)
        draw_box((SDL_FRect){x, top + (height - height * part) * at, 3.0f, height * part}, draw_color("#54678f", 1.0f));
}

static void open_folder(const char *folder)
{
    char url[640];
    SDL_CreateDirectory(folder);
    SDL_snprintf(url, sizeof url, "file:///%s", folder);
    if (!window_show_outside(url))
        log_line("%s does not open: %s", folder, SDL_GetError());
}

void column_import(const char *const *files, int count)
{
    char number[16];
    import_t result = saves_import(files, count);
    games_refresh();
    old_saves_look();
    if (result.taken) {
        SDL_snprintf(number, sizeof number, "%d", result.taken);
        if (result.game != preferences.game)
            menu_choose(result.game);
        menu_say(phrase(result.taken > 1 ? SAY_IMPORTED_MANY : SAY_IMPORTED), result.taken > 1 ? number : result.name);
    } else if (result.failed) {
        menu_say(phrase(SAY_IMPORT_FAILED), "");
    } else if (result.missing_game >= 0) {
        menu_say(phrase(SAY_IMPORT_NO_GAME), games[result.missing_game].name);
    } else {
        menu_say(phrase(result.known ? SAY_IMPORT_KNOWN : SAY_IMPORT_FOREIGN), "");
    }
}

void column_export(const char *wanted)
{
    char path[1100];
    SDL_strlcpy(path, wanted, sizeof path);
    bool ok = saves_export(path, sizeof path) > 0;
    const char *name = path;
    for (const char *c = path; *c; c++)
        if (*c == '/' || *c == '\\')
            name = c + 1;
    menu_say(phrase(ok ? SAY_EXPORTED : SAY_NOT_EXPORTED), name);
}

static void draw_exchange(float *top)
{
    static SDL_DialogFileFilter filters[2];
    static char name[64];
    static const char *files[MOST_FILES];
    bool any = false;
    int count = SDL_SetAtomicInt(&import_ready, 0);
    for (int i = 0; i < count; i++)
        files[i] = imported[i];
    if (count)
        column_import(files, count);
    if (SDL_SetAtomicInt(&export_ready, 0))
        column_export(exported);
    for (int i = 0; i < GAMES; i++)
        any |= games[i].save_count > 0;
    filters[0] = (SDL_DialogFileFilter){phrase(SAY_SAVE_FILES), "sav;zip"};
    filters[1] = (SDL_DialogFileFilter){phrase(SAY_SAVE_FILES), "zip"};
    if (half_entry(ENTRY_OTHERS + 3, *top, false, phrase(SAY_IMPORT)) && !dialog_open && !options.seconds) {
        dialog_open = true;
        SDL_ShowOpenFileDialog(take_import, NULL, SDL_GL_GetCurrentWindow(), &filters[0], 1, NULL, true);
    }
    if (any && half_entry(ENTRY_OTHERS + 4, *top, true, phrase(SAY_EXPORT)) && !dialog_open && !options.seconds) {
        dialog_open = true;
        saves_file_name(name, sizeof name);
        SDL_ShowSaveFileDialog(take_export, NULL, SDL_GL_GetCurrentWindow(), &filters[1], 1, name);
    }
    *top += SMALL_STEP;
}

static void draw_old(int number, float *top)
{
    const char *files[OLD_SAVES];
    if (old_saves_found(number) && small_entry(ENTRY_OTHERS + 5, top, old_text(number, SAY_TAKE_OLD_ONE, SAY_TAKE_OLD)))
        column_import(files, old_saves_files(number, files));
}

static menu_action_t draw_saves(const game_t *game, int number, int *row)
{
    menu_action_t action = MENU_NOTHING;
    float top = TEXT_TOP;
    title(phrase(SAY_SAVES));
    if (game->save_count) {
        SDL_FRect view = {COLUMN_LEFT - 12.0f, TEXT_TOP, COLUMN_WIDTH + 24.0f, SAVE_STEP * (float)SDL_min(game->save_count, SAVES_SHOWN)};
        float offset = ui_list(LIST_COLUMN, view, true);
        draw_clip(view.y, view.y + view.h, 10.0f, game->save_count > SAVES_SHOWN ? 14.0f : 0.0f);
        for (int i = 0; i < game->save_count; i++) {
            SDL_FPoint at = {COLUMN_LEFT, view.y + (float)i * SAVE_STEP - offset};
            if (parts_entry(FIRST_SAVE + i, at, COLUMN_WIDTH, SAVE_SIZE, SAVE_LINE, game->saves[i].name, phrases_date(game->saves[i].time)) && game->state == GAME_PLAYABLE) {
                *row = i;
                action = MENU_PLAY;
            }
        }
        draw_clip(0, 0, 0, 0);
        ui_list_end((float)game->save_count * SAVE_STEP);
        draw_bar(LIST_COLUMN, COLUMN_LEFT + COLUMN_WIDTH + 10.0f, view.y + 8.0f, view.h - 16.0f);
        top = view.y + view.h + 8.0f;
        draw_exchange(&top);
        if (half_entry(ENTRY_OTHERS, top, false, phrase(SAY_BACK_UP))) {
            char name[96];
            bool ok = games_back_up(number, 0, name, sizeof name);
            menu_say(phrase(ok ? SAY_BACKED_UP : SAY_NOT_BACKED_UP), name);
        }
        if (half_entry(ENTRY_OTHERS + 2, top, true, phrase(SAY_OPEN_FOLDER)))
            open_folder(game->saves_folder);
        top += SMALL_STEP;
        draw_old(number, &top);
        if (game->state == GAME_PLAYABLE && small_entry(ENTRY_OTHERS + 1, &top, phrase(SAY_START_MENU))) {
            *row = -1;
            action = MENU_PLAY;
        }
    } else {
        top = paragraph(SAY_NO_SAVES_HERE, game->name);
        draw_old(number, &top);
        draw_exchange(&top);
        if (game->title[0] && small_entry(ENTRY_OTHERS + 2, &top, phrase(SAY_OPEN_FOLDER)))
            open_folder(game->saves_folder);
    }
    if (back_entry(top, true))
        menu_open(PAGE_MAIN);
    return action;
}

static void draw_steps(void)
{
    char part[16];
    float top = TEXT_TOP + 6.0f;
    title(games[work.game].name);
    for (int i = 0; i < STEPS; i++, top += 40.0f) {
        bool now = i == (int)work.step, done = i < (int)work.step;
        SDL_FColor color = now ? parts_white : done ? parts_text : draw_color("#8d97ad", 1.0f);
        font_t font = now ? FONT_BOLD : FONT_TEXT;
        SDL_snprintf(part, sizeof part, "%d %%", (int)(work.part * 100.0f));
        draw_text(font, 21.0f, COLUMN_LEFT, parts_baseline(top, 38.0f, 21.0f), ALIGN_LEFT, color, phrase((phrase_t)(SAY_STEP_READ + i)));
        if (now || done)
            draw_text(font, 21.0f, COLUMN_LEFT + COLUMN_WIDTH, parts_baseline(top, 38.0f, 21.0f), ALIGN_RIGHT, color, done ? phrase(SAY_STEP_DONE) : part);
    }
    top += 14.0f;
    if (back_entry(top, false))
        menu_open(PAGE_MAIN);
    top += STEP;
    if (entry(ENTRY_OTHERS, &top, SAY_STOP))
        work_stop();
}

static void draw_failed(void)
{
    static const struct {
        const char *error;
        phrase_t text;
    } reasons[] = {
        {"unknown", SAY_FAILED_UNKNOWN},     {"nothing", SAY_FAILED_NOTHING}, {"broken", SAY_FAILED_BROKEN}, {"space", SAY_FAILED_SPACE},
        {"translate", SAY_FAILED_TRANSLATE}, {"build", SAY_FAILED_BUILD},     {"tools", SAY_FAILED_TOOLS},   {"stopped", SAY_STOPPED},
    };
    phrase_t reason = SAY_FAILED_OTHER;
    for (size_t i = 0; i < SDL_arraysize(reasons); i++)
        if (!strcmp(work.error, reasons[i].error))
            reason = reasons[i].text;
    title(games[work.game].name);
    float top = paragraph(reason, work.detail);
    if (entry(ENTRY_OTHERS, &top, SAY_AGAIN)) {
        work_forget();
        menu_open(PAGE_SOURCE);
    }
    if (back_entry(top, false)) {
        work_forget();
        menu_open(PAGE_MAIN);
    }
}

static void unload(int number)
{
    maker_stop();
    artwork_hold(number);
    bool ok = games_unload(number);
    artwork_release();
    menu_say(phrase(ok ? SAY_UNLOADED : SAY_NOT_UNLOADED), games[number].name);
    if (ok)
        menu_open(PAGE_MAIN);
}

static void draw_disc(const game_t *game, int number)
{
    title(phrase(SAY_DISC));
    float top = paragraph(game->state == GAME_PLAYABLE ? SAY_READY : games_waits(number) ? SAY_WAITS_DISC : SAY_ONLY_READ, game->name);
    if (entry(ENTRY_OTHERS, &top, SAY_READ_AGAIN))
        menu_open(PAGE_SOURCE);
    if (entry(ENTRY_OTHERS + 1, &top, SAY_UNLOAD))
        unload(number);
    if (back_entry(top, false))
        menu_open(PAGE_MAIN);
}

static void draw_sources(const game_t *game, int number)
{
    static const SDL_DialogFileFilter filters[] = {{"ISO, ZIP", "iso;zip"}};
    char text[80];
    title(phrase(SAY_LOAD_DISC));
    if (work.state == WORK_RUNNING) {
        float after = paragraph(SAY_OTHER_READING, games[work.game].name);
        if (back_entry(after, false))
            menu_open(PAGE_MAIN);
        return;
    }
    float top = paragraph(SAY_OWN_DISC, game->name);
    bool back = games_was_unloaded(number), small = drive_count + back > 1;
    for (int i = 0; i < drive_count + 3; i++) {
        int id = ENTRY_OTHERS + i;
        if (i == 0 && !back)
            continue;
        if (i == 0)
            SDL_strlcpy(text, phrase(SAY_PUT_BACK), sizeof text);
        else if (i <= drive_count)
            SDL_snprintf(text, sizeof text, phrase(SAY_DRIVE), drives[i - 1].path);
        else
            SDL_strlcpy(text, phrase(i == drive_count + 1 ? SAY_FILE : SAY_FOLDER), sizeof text);
        bool pressed = parts_entry(id, (SDL_FPoint){COLUMN_LEFT, top}, COLUMN_WIDTH, small ? SMALL_SIZE + 2.0f : SIZE, small ? SMALL_LINE : LINE, text, NULL);
        top += small ? SMALL_STEP + 2.0f : STEP;
        if (!pressed || dialog_open)
            continue;
        if (i == 0) {
            if (games_put_back(number))
                menu_open(PAGE_MAIN);
        } else if (i <= drive_count) {
            menu_take_source(drives[i - 1].path);
        } else if (!options.seconds) {
            dialog_open = true;
            if (i == drive_count + 1)
                SDL_ShowOpenFileDialog(take_picked, NULL, SDL_GL_GetCurrentWindow(), filters, SDL_arraysize(filters), NULL, false);
            else
                SDL_ShowOpenFolderDialog(take_picked, NULL, SDL_GL_GetCurrentWindow(), NULL, false);
        }
    }
    if (back_entry(top, small))
        menu_open(PAGE_MAIN);
}

static menu_action_t draw_quit(void)
{
    bool busy = work.state == WORK_RUNNING;
    float top = LIST_TOP;
    title(phrase(SAY_QUIT_ASK));
    if (busy)
        top = paragraph(SAY_QUIT_WHILE_READING, "");
    if (busy ? entry(ENTRY_BACK, &top, SAY_KEEP_READING) : back_entry(top, false))
        menu_open(PAGE_MAIN);
    top += busy ? 0.0f : STEP;
    return entry(ENTRY_OTHERS, &top, busy ? SAY_QUIT_ANYWAY : SAY_QUIT_YES) ? MENU_QUIT : MENU_NOTHING;
}

static SDL_EnumerationResult SDLCALL take_newest(void *newest, const char *folder, const char *name)
{
    char path[1024];
    SDL_PathInfo info;
    SDL_snprintf(path, sizeof path, "%s%s", folder, name);
    if (SDL_strcasestr(name, ".txt") && SDL_GetPathInfo(path, &info) && info.modify_time >= games_started() && SDL_strcmp(path, newest) > 0)
        SDL_strlcpy(newest, path, 1024);
    return SDL_ENUM_CONTINUE;
}

static menu_action_t draw_crash(int *row)
{
    static char report[1024];
    char folder[1024];
    static SDL_Time looked;
    static bool by_mod;
    if (looked != games_started())
        by_mod = mod_list_blames(games[preferences.game].folder, looked = games_started());
    float top = paragraph(by_mod ? SAY_CRASHED_BY_MOD : SAY_CRASHED_WHAT, "") + 6.0f;
    title(phrase(SAY_CRASHED));
    if (icon_entry(ENTRY_FIRST, &top, ICON_ABOUT, phrase(SAY_OPEN_REPORT), NULL)) {
        SDL_snprintf(folder, sizeof folder, "%s/" CRASH_FOLDER, games_settings_folder());
        report[0] = 0;
        SDL_EnumerateDirectory(folder, take_newest, report);
        if (!report[0])
            SDL_snprintf(report, sizeof report, "%s/%s.log", games_settings_folder(), games[preferences.game].id);
        open_folder(report);
    }
    if (icon_entry(ENTRY_SAVES, &top, ICON_PLAY, phrase(SAY_RIDE_AGAIN), NULL)) {
        *row = games[preferences.game].save_count ? 0 : -1;
        menu_open(PAGE_MAIN);
        return MENU_PLAY;
    }
    if (back_entry(top, false))
        menu_open(PAGE_MAIN);
    return MENU_NOTHING;
}

menu_action_t column_draw(page_t page, int *row)
{
    int number = preferences.game;
    const game_t *game = &games[number];
    if (SDL_GetAtomicInt(&picked_ready)) {
        SDL_SetAtomicInt(&picked_ready, 0);
        menu_take_source(picked);
    }
    if (page != PAGE_SAVES || !game->save_count) {
        ui_list(LIST_COLUMN, everything, true);
        ui_list_end(0.0f);
    }
    if (page == PAGE_SAVES)
        return draw_saves(game, number, row);
    if (page == PAGE_QUIT)
        return draw_quit();
    if (page == PAGE_CRASH)
        return draw_crash(row);
    if (page == PAGE_MAIN)
        return draw_main(game, number, row);
    if (reads(number))
        draw_steps();
    else if (work.state == WORK_FAILED && work.game == number)
        draw_failed();
    else if (page == PAGE_SOURCE || game->state == GAME_MISSING)
        draw_sources(game, number);
    else
        draw_disc(game, number);
    return MENU_NOTHING;
}
