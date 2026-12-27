#include "texts.h"

#include <SDL3/SDL.h>
#include <stdint.h>
#include <string.h>

#include "font_pictures.h"
#include "log.h"
#include "options.h"
#include "words.h"

#define FILE_NAME "Word.pxw"
#define HEADER 16
#define NUMBERS 8
#define LONGEST 8192
#define KEY 128
#define RULES 14

typedef struct {
    const char *from, *to;
} rule_t;

static const rule_t rules[][RULES] = {
    {{"Click on the left mouse button", "Press {click}"}, {"the left mouse button", "{click}"},
     {"Left-click on the mouse", "Press {click}"}, {"Left-clicking on", "{click} on"},
     {"left-clicking on", "pressing {click} on"}, {"Left-click", "{click}"}, {"pressing Space", "pressing {jump}"},
     {"pressing M.", "pressing {map}."}},
    {{"der linken Maustaste", "{click}"}, {"die linke Maustaste", "{click}"}, {"die rechte Maustaste", "{camera}"},
     {"Leertaste:", "{jump}"}, {"die Leertaste", "{jump}"}, {"die Taste M", "{map}"}},
    {{"vänster musknapp", "{click}"}, {"höger musknapp", "{camera}"}, {"vänsterklickar", "klickar {click}"},
     {"vänsterklicka", "klicka {click}"}, {"Mellanslag:", "{jump}"}, {"mellanslagstangenten", "{jump}"},
     {"klicka på M.", "klicka på {map}."}},
    {{"venstre museknapp", "{click}"}, {"høyre museknapp", "{camera}"}, {"venstreklikker", "klikker {click}"},
     {"venstreklikke", "klikke {click}"}, {"Venstreklikk", "Klikk {click}"}, {"Mellomromstasten:", "{jump}"},
     {"Space (mellomroms)-tasten", "{jump}"}, {"trykke M.", "trykke {map}."}},
    {{"vasen hiiripainike", "{click}"}, {"vasenta hiiripainiketta", "{click}"}, {"hiiren vasenta painiketta", "{click}"},
     {"vasemmalla hiiripainikkeella", "{click}"}, {"oikea hiiripainike", "{camera}"}, {"Välilyönti:", "{jump}"},
     {"välilyöntipainiketta", "{jump}"}, {"M-näppäintä", "{map}"}},
    {{"levého tlačítka myši", "{click}"}, {"levé tlačítko myši", "{click}"}, {"levého tlačítka", "{click}"},
     {"pravé tlačítko myši", "{camera}"}, {"Mezerník:", "{jump}"}, {"mezerníku", "{jump}"}, {"tlačítka M.", "{map}."}},
    {{"bal egérgomb", "{click} gomb"}, {"jobb egérgomb", "{camera} gomb"}, {"Szóköz:", "{jump}"},
     {"szóközbillentyűvel", "{jump} gombbal"}, {"Az M ", "{map} "}},
};

static const struct {
    char letter;
    const char *function;
} letters[] = {{'W', "forward"}, {'S', "back"}, {'A', "left"}, {'D', "right"}, {'X', "brake"}};

typedef struct {
    char *text;
    size_t used, size;
} output_t;

static void add(output_t *output, const char *text, size_t length)
{
    if (output->used + length >= output->size)
        return;
    memcpy(output->text + output->used, text, length);
    output->used += length;
    output->text[output->used] = 0;
}

static void add_symbol(output_t *output, const char *function, size_t length)
{
    char name[16];
    SDL_strlcpy(name, function, SDL_min(length + 1, sizeof name));
    const char *symbol = font_pictures_symbol(name);
    add(output, symbol, strlen(symbol));
}

static void add_replacement(output_t *output, const char *text)
{
    while (*text) {
        const char *end = *text == '{' ? strchr(text, '}') : NULL;
        if (end)
            add_symbol(output, text + 1, (size_t)(end - text) - 1);
        else
            add(output, text, 1);
        text = end ? end + 1 : text + 1;
    }
}

static size_t replace_letter(output_t *output, const char *text)
{
    if (!text[0] || (text[1] != ':' && text[1] != '.'))
        return 0;
    for (size_t i = 0; i < SDL_arraysize(letters); i++) {
        if (letters[i].letter != text[0])
            continue;
        add_symbol(output, letters[i].function, strlen(letters[i].function));
        return 2;
    }
    return 0;
}

static size_t replace_words(output_t *output, int language, const char *text)
{
    for (int i = 0; i < RULES && rules[language][i].from; i++) {
        const rule_t *rule = &rules[language][i];
        size_t length = strlen(rule->from);
        if (strncmp(text, rule->from, length))
            continue;
        add_replacement(output, rule->to);
        return length;
    }
    return 0;
}

bool texts_replace(int language, const char *key, const char *text, char *result, size_t size)
{
    output_t output = {result, 0, size};
    bool changed = false, starts_line = true;
    result[0] = 0;
    if (language < 0 || language >= (int)SDL_arraysize(rules) || !strstr(key, "Tutorial") || strstr(key, "_Header"))
        return false;
    while (*text) {
        size_t taken = starts_line ? replace_letter(&output, text) : 0;
        if (!taken)
            taken = replace_words(&output, language, text);
        changed |= taken != 0;
        starts_line = !taken && *text == '\n';
        if (!taken)
            add(&output, text, 1);
        text += taken ? taken : 1;
    }
    return changed;
}

static uint32_t number_at(const Uint8 *data)
{
    uint32_t number;
    memcpy(&number, data, sizeof number);
    return number;
}

static void write_part(HANDLE file, const void *data, size_t size)
{
    DWORD written;
    WriteFile(file, data, (DWORD)size, &written, NULL);
}

static bool copy_text(const Uint8 *data, size_t size, size_t *at)
{
    if (*at + sizeof(uint32_t) > size)
        return false;
    uint32_t length = number_at(data + *at);
    *at += sizeof length + length;
    return *at <= size;
}

static int write_texts(HANDLE file, const Uint8 *data, size_t size)
{
    static char text[LONGEST], result[LONGEST];
    char key[KEY];
    int changed = 0;
    size_t at = HEADER;
    write_part(file, data, HEADER);
    while (at + NUMBERS < size) {
        size_t start = at, key_at = at + NUMBERS, text_at = key_at;
        at = key_at;
        if (!copy_text(data, size, &text_at) || (at = text_at, !copy_text(data, size, &at)))
            return -1;
        uint32_t key_length = number_at(data + key_at), length = number_at(data + text_at);
        bool fits = key_length < sizeof key && length < sizeof text;
        if (fits) {
            memcpy(key, data + key_at + sizeof key_length, key_length);
            memcpy(text, data + text_at + sizeof length, length);
            key[key_length] = text[length] = 0;
        }
        if (!fits || !texts_replace(words_language(), key, text, result, sizeof result)) {
            write_part(file, data + start, at - start);
            continue;
        }
        uint32_t new_length = (uint32_t)strlen(result);
        write_part(file, data + start, text_at - start);
        write_part(file, &new_length, sizeof new_length);
        write_part(file, result, new_length);
        changed++;
    }
    write_part(file, data + at, size - at);
    return changed;
}

HANDLE texts_open(const char *name)
{
    char folder[MAX_PATH], path[MAX_PATH];
    size_t length = strlen(name), size;
    if (options.original || length < strlen(FILE_NAME) || _stricmp(name + length - strlen(FILE_NAME), FILE_NAME))
        return INVALID_HANDLE_VALUE;
    char chosen[MAX_PATH];
    Uint8 *data = SDL_LoadFile(words_file(name, chosen, sizeof chosen), &size);
    HANDLE file = INVALID_HANDLE_VALUE;
    if (data && size > HEADER && GetTempPathA(sizeof folder, folder) && GetTempFileNameA(folder, "sr", 0, path))
        file = CreateFileA(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, NULL);
    int changed = file == INVALID_HANDLE_VALUE ? -1 : write_texts(file, data, size);
    SDL_free(data);
    log_line("texts: %d with pictures of keys and buttons", changed);
    if (changed < 0 && file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
        return INVALID_HANDLE_VALUE;
    }
    if (file != INVALID_HANDLE_VALUE)
        SetFilePointer(file, 0, NULL, FILE_BEGIN);
    return file;
}
