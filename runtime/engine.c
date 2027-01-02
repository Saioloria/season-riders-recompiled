#include "engine.h"

#include <SDL3/SDL.h>
#include <string.h>
#include <windows.h>

#include "engine_info.h"
#include "focus.h"
#include "guest.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "pad_state.h"
#include "quest_log.h"
#include "view.h"
#include "words.h"

#define METHOD_MESSAGE 0x08
#define METHOD_EVENT 0x90
#define METHOD_ACCEPTS 0xBC
#define MESSAGE_ICON BASIC_MESSAGE(0x1AF)
#define MESSAGE_SET_TEXT 0x2755
#define MESSAGE_GET_TEXT 0x2756
#define TRANSLATED 2048
#define MESSAGE_SET_ACTIVE 0xFE
#define NO_ICON 0xFFFFFFFFu
#define PERSON_IN_REACH 0x130
#define THING_IN_REACH 0x1A4
#define PERSON_QUESTS 0x138
#define PERSON_QUESTS_END 0x13C
#define QUEST_ROLE 4
#define QUEST_SIZE 8
#define ROLE_GIVES 2
#define ROLE_TAKES_BACK 4
#define MESSAGE_ANSWERS 0x38A9
#define MESSAGE_ANSWER_CLICKS 0x38AC
#define MESSAGE_IGNORE_CLICKS 0x38AD
#define RIDER_IS_NEAR 0x20
#define THING_KIND 0xE8
#define THING_ITEMS 0x15C
#define KIND_HORSE 3
#define EVENT_BUTTON_CLICK 0x2914
#define OBJECT_NAME 0x08
#define FILLED 3072
#define TEXT_TABLE 0x3B8
#define SCRIPT_LENGTH 1024
#define GET_OFF "if( global/Player.GetPlayerTPState() == 6 ) { global/Player.PlayerTPExitTransport(); }"
#define MESSAGE_ENTER_TRANSPORT 0x44B7
#define MESSAGE_ROW_COUNT 0x2E12
#define MESSAGE_CHOOSE_ROW 0x2E15
#define EVENT_ROW_CHOSEN 0x2E11
#define LIST_OWNER 0x240
#define LIST_SELECTED 0x434

typedef struct {
    uint32_t unused;
    union {
        char letters[16];
        uint32_t pointer;
    } text;
    uint32_t length, capacity;
} string_t;

bool engine_text_is_utf8;
static char queued[256];
static request_t queued_request;
static volatile LONG waiting;

uint32_t engine_find(const char *path)
{
    if (!engine_info.engine_object || !engine_info.find_object || !MEM32(engine_info.engine_object))
        return 0;
    mach_enter();
    size_t size = strlen(path) + 1;
    uint32_t arguments[3] = {guest_push(path, size), 0, 0};
    g_ecx = MEM32(engine_info.engine_object);
    native32_call_guest(engine_info.find_object, 3, arguments);
    guest_pop(NULL, size);
    uint32_t object = g_eax;
    mach_leave();
    return object;
}

uint32_t engine_font(const char *name)
{
    if (!engine_info.resources || !engine_info.load_font || !MEM32(engine_info.resources))
        return 0;
    mach_enter();
    size_t size = strlen(name) + 1;
    uint32_t arguments[4] = {guest_push(name, size), 0, 0, 0};
    g_ecx = MEM32(engine_info.resources);
    native32_call_guest(engine_info.load_font, 4, arguments);
    guest_pop(NULL, size);
    uint32_t font = g_eax;
    mach_leave();
    return font;
}

static uint32_t call_method(uint32_t object, uint32_t method, uint32_t first, uint32_t second, uint32_t third)
{
    uint32_t arguments[3] = {first, second, third};
    mach_enter();
    g_ecx = object;
    native32_call_guest(MEM32(MEM32(object) + method), 3, arguments);
    uint32_t result = g_eax;
    mach_leave();
    return result;
}

uint32_t engine_message(uint32_t object, uint32_t message, uint32_t first, uint32_t second)
{
    return call_method(object, METHOD_MESSAGE, message, first, second);
}

void engine_ask(uint32_t object, uint32_t message, void *data, size_t size, uint32_t second)
{
    mach_enter();
    engine_message(object, message, guest_push(data, size), second);
    guest_pop(data, size);
    mach_leave();
}

bool engine_event(const char *path, uint32_t event)
{
    uint32_t object = engine_find(path);
    if (!object && !strchr(path, '/'))
        object = view_find(MEM32(engine_info.engine_object), path);
    if (object)
        call_method(object, METHOD_EVENT, event, 0, 0);
    return object != 0;
}

static bool is_shown(const char *content)
{
    uint32_t view = engine_find(content), window = view ? view_parent(view) : 0;
    return window && view_is_started(view) && view_class(window) == CLASS_WINDOW && view_is_started(window);
}

bool engine_in_competition(void)
{
    static bool was;
    bool competes = is_shown("global/CompetitionWindow") || is_shown("global/CompetitionWindowDressage");
    if (competes != was)
        log_line("competition: %s", competes ? "begins" : "is over");
    was = competes;
    return competes;
}

void engine_click(uint32_t object)
{
    call_method(object, METHOD_EVENT, EVENT_BUTTON_CLICK, 0, 0);
}

uint32_t engine_row_count(uint32_t list)
{
    uint32_t owner = MEM32(list + LIST_OWNER), size[2] = {0, 0};
    if (owner)
        engine_ask(owner, MESSAGE_ROW_COUNT, size, sizeof size, 0);
    return size[1];
}

bool engine_choose_row(uint32_t list, uint32_t row)
{
    uint32_t owner = MEM32(list + LIST_OWNER), rows = engine_row_count(list);
    if (row >= rows)
        return false;
    for (uint32_t i = 0; i <= rows; i++) {
        uint32_t choice[3] = {0, i < rows ? i : row, i == rows};
        engine_ask(owner, MESSAGE_CHOOSE_ROW, choice, sizeof choice, list);
    }
    MEM32(list + LIST_SELECTED) = row;
    call_method(list, METHOD_EVENT, EVENT_ROW_CHOSEN, owner, 0);
    return true;
}

uint32_t engine_copy(uint32_t object, uint32_t parent)
{
    if (!engine_info.copy_object)
        return 0;
    mach_enter();
    g_ecx = object;
    native32_call_guest(engine_info.copy_object, 1, &parent);
    uint32_t copy = g_eax;
    mach_leave();
    return copy;
}

static void assign(uint32_t string, const char *text)
{
    size_t size = strlen(text) + 1;
    mach_enter();
    uint32_t arguments[2] = {guest_push(text, size), (uint32_t)size - 1};
    g_ecx = string;
    native32_call_guest(engine_info.assign_text, 2, arguments);
    guest_pop(NULL, size);
    mach_leave();
}

void engine_run_script(uint32_t object, const char *script)
{
    char text[SCRIPT_LENGTH];
    if (!engine_info.run_script || strcpy_s(text, sizeof text, script))
        return;
    mach_enter();
    uint32_t arguments[2] = {guest_push(text, sizeof text), 0};
    g_ecx = object;
    native32_call_guest(engine_info.run_script, 2, arguments);
    guest_pop(NULL, sizeof text);
    mach_leave();
}

void engine_get_off(void)
{
    engine_run_script(MEM32(engine_info.engine_object), GET_OFF);
    log_line("horse: the rider gets off");
}

void engine_set_click(uint32_t object, const char *script)
{
    uint32_t text = view_click_script(object);
    if (text && engine_info.assign_text)
        assign(text, script);
}

void engine_set_name(uint32_t object, const char *name)
{
    if (engine_info.assign_text)
        assign(object + OBJECT_NAME, name);
}

void engine_set_active(uint32_t object, bool active)
{
    uint32_t value = active;
    engine_ask(object, MESSAGE_SET_ACTIVE, &value, sizeof value, 0);
}

void engine_fill_text(char *text, size_t size)
{
    static WCHAR letters[FILLED];
    if (!engine_info.fill_text || !MultiByteToWideChar(CP_UTF8, 0, text, -1, letters, FILLED))
        return;
    mach_enter();
    uint32_t place = guest_push(letters, sizeof letters);
    g_ecx = MEM32(engine_info.engine_object);
    native32_call_guest(engine_info.fill_text, 1, &place);
    const WCHAR *filled = (const WCHAR *)guest_pointer(g_eax);
    if (filled)
        WideCharToMultiByte(CP_UTF8, 0, filled, -1, text, (int)size, NULL, NULL);
    guest_pop(NULL, sizeof letters);
    mach_leave();
}

static void translate_views(uint32_t object, int *changed)
{
    char now[TRANSLATED];
    for (uint32_t i = 0; i < view_child_count(object); i++) {
        uint32_t child = view_child(object, i);
        if (!child)
            continue;
        if (view_is_view(child)) {
            string_t string = {0, {{0}}, 0, 15};
            engine_text_is_utf8 = true;
            engine_ask(child, MESSAGE_GET_TEXT, &string, sizeof string, 0);
            engine_text_is_utf8 = false;
            const char *text = string.capacity > 15 ? guest_pointer(string.text.pointer) : string.text.letters;
            if (string.length && words_translate(text, now, sizeof now)) {
                engine_set_text(child, now);
                ++*changed;
            }
        }
        translate_views(child, changed);
    }
}

void engine_translate_views(void)
{
    int changed = 0;
    translate_views(MEM32(engine_info.engine_object), &changed);
    log_line("words: %d labels in the other language", changed);
}

void engine_load_texts(const char *path)
{
    uint32_t engine = MEM32(engine_info.engine_object), table = engine ? MEM32(engine + TEXT_TABLE) : 0;
    size_t size = strlen(path) + 1;
    if (!engine_info.load_texts || !table)
        return;
    mach_enter();
    uint32_t place = guest_push(path, size);
    g_ecx = table;
    native32_call_guest(engine_info.load_texts, 1, &place);
    guest_pop(NULL, size);
    mach_leave();
}

void engine_set_text(uint32_t object, const char *text)
{
    string_t string = {0, {{0}}, (uint32_t)strlen(text), 15};
    size_t size = string.length + 1;
    mach_enter();
    if (string.length < sizeof string.text.letters) {
        strcpy_s(string.text.letters, sizeof string.text.letters, text);
    } else {
        string.text.pointer = guest_push(text, size);
        string.capacity = string.length;
    }
    engine_text_is_utf8 = true;
    engine_ask(object, MESSAGE_SET_TEXT, &string, sizeof string, 0);
    engine_text_is_utf8 = false;
    if (size > sizeof string.text.letters)
        guest_pop(NULL, size);
    mach_leave();
}

bool engine_icon(uint32_t object, float *size)
{
    struct {
        uint32_t icon;
        float size;
    } answer = {NO_ICON, 1.0f};
    engine_ask(object, MESSAGE_ICON, &answer, sizeof answer, 0);
    *size = answer.size;
    return answer.icon != NO_ICON;
}

bool engine_accepts(uint32_t object, uint32_t carried)
{
    mach_enter();
    g_ecx = object;
    native32_call_guest(MEM32(MEM32(object) + METHOD_ACCEPTS), 1, &carried);
    bool accepted = g_eax != 0;
    mach_leave();
    return accepted;
}

bool engine_answers(uint32_t object)
{
    uint32_t answers = 1;
    engine_ask(object, MESSAGE_ANSWERS, &answers, sizeof answers, 0);
    return answers != 0;
}

bool engine_has_words(uint32_t person)
{
    uint32_t place = MEM32(person + PERSON_QUESTS), end = MEM32(person + PERSON_QUESTS_END);
    for (; place && place < end; place += QUEST_SIZE) {
        uint32_t state = MEM32(MEM32(place) + QUEST_STATE), role = MEM32(place + QUEST_ROLE);
        if (state == STATE_OFFERED ? role & ROLE_GIVES : (state == STATE_ACTIVE || state == STATE_READY) && role & ROLE_TAKES_BACK)
            return true;
    }
    return false;
}

bool engine_in_reach(uint32_t object)
{
    return MEM32(object + (view_class(object) == CLASS_PERSON ? PERSON_IN_REACH : THING_IN_REACH)) != 0;
}

bool engine_set_in_reach(uint32_t object, bool in_reach)
{
    bool person = view_class(object) == CLASS_PERSON;
    bool saddle = !person && MEM32(object + THING_KIND) == KIND_HORSE && !MEM32(object + THING_ITEMS);
    if (in_reach && saddle && engine_find("global/Player/Items/Hat/Hat_D"))
        return false;
    uint32_t who = RIDER_IS_NEAR;
    engine_ask(object, in_reach ? MESSAGE_ANSWER_CLICKS : MESSAGE_IGNORE_CLICKS, &who, sizeof who, 0);
    MEM32(object + (person ? PERSON_IN_REACH : THING_IN_REACH)) = in_reach;
    return true;
}

void engine_queue(request_t request, const char *path)
{
    strcpy_s(queued, sizeof queued, path);
    queued_request = request;
    InterlockedExchange(&waiting, 1);
}

static bool mount(void)
{
    uint32_t player = engine_find("global/Player"), horse = engine_find("global/Horse");
    if (player && horse)
        engine_ask(player, MESSAGE_ENTER_TRANSPORT, &horse, sizeof horse, 0);
    return player && horse;
}

static void go_to_open_place(void)
{
    static const char *const places[] = {"global/WarpPoints/ScarecrowHill", "global/WarpPoints/CapePoint_Stable", "global/E3_Race_05/Race/StartPos", "global/E4_Race_04/Race/StartPos"};
    char script[160];
    for (size_t i = 0; i < SDL_arraysize(places); i++) {
        if (!engine_find(places[i]))
            continue;
        SDL_snprintf(script, sizeof script, "global/Horse.SetOrientationByObject(\"%s\");", places[i]);
        engine_run_script(MEM32(engine_info.engine_object), script);
        return;
    }
    log_line("there is no open place to ride");
}

static void ride_when_asked(void)
{
    static bool was_down;
    bool down = pad_state.mount;
    if (down && !was_down && !pad_state_riding())
        engine_queue(REQUEST_MOUNT, "");
    was_down = down;
}

void engine_run_queue(void)
{
    if (options.ride)
        ride_when_asked();
    if (waiting && queued_request == REQUEST_MOUNT && !focus_shows_world())
        return;
    if (!InterlockedExchange(&waiting, 0))
        return;
    if (queued_request == REQUEST_SCRIPT) {
        engine_run_script(MEM32(engine_info.engine_object), queued);
        return;
    }
    if (queued_request == REQUEST_TREE) {
        view_log_tree(queued);
        return;
    }
    if (queued_request == REQUEST_QUESTS) {
        quest_log_report();
        return;
    }
    if (queued_request == REQUEST_OPEN_PLACE) {
        go_to_open_place();
        return;
    }
    bool done = queued_request == REQUEST_MOUNT ? mount() : engine_event(queued, EVENT_BUTTON_CLICK);
    log_line("%s %s: %s", queued_request == REQUEST_MOUNT ? "mount" : "click on", queued,
             done ? "done" : "there is no such object");
}
