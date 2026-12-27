#include "json.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "disk.h"

#define DEEPEST 64

typedef enum { TEXT, NUMBER, WORD, LIST, OBJECT } kind_t;

struct json {
    kind_t kind;
    char *name, *text;
    json_t *first, *next;
};

typedef struct {
    const char *at;
    int depth;
} reader_t;

static bool read_value(reader_t *reader, json_t **value);

static void skip_space(reader_t *reader)
{
    reader->at += strspn(reader->at, " \t\r\n");
}

static bool take(reader_t *reader, char letter)
{
    skip_space(reader);
    if (*reader->at != letter)
        return false;
    reader->at++;
    return true;
}

static bool read_code(const char *at, uint32_t *code)
{
    *code = 0;
    for (int i = 0; i < 4; i++) {
        const char *digits = "0123456789abcdef", *digit;
        char letter = at[i] >= 'A' && at[i] <= 'F' ? (char)(at[i] + 32) : at[i];
        digit = letter ? strchr(digits, letter) : NULL;
        if (!digit)
            return false;
        *code = *code << 4 | (uint32_t)(digit - digits);
    }
    return true;
}

static char *put_letter(char *to, uint32_t code)
{
    int more = code < 0x80 ? 0 : code < 0x800 ? 1 : code < 0x10000 ? 2 : 3;
    static const uint8_t marks[] = {0, 0xC0, 0xE0, 0xF0};
    *to++ = (char)(marks[more] | code >> (6 * more));
    while (more--)
        *to++ = (char)(0x80 | (code >> (6 * more) & 0x3F));
    return to;
}

static bool read_escape(reader_t *reader, char **to)
{
    static const char names[] = "\"\\/bfnrt", letters[] = "\"\\/\b\f\n\r\t";
    char name = *reader->at;
    const char *known = name ? strchr(names, name) : NULL;
    if (known) {
        *(*to)++ = letters[known - names];
        reader->at++;
        return true;
    }
    uint32_t code, second;
    if (name != 'u' || !read_code(reader->at + 1, &code))
        return false;
    reader->at += 5;
    if (code >= 0xD800 && code < 0xDC00 && reader->at[0] == '\\' && reader->at[1] == 'u' && read_code(reader->at + 2, &second)
        && second >= 0xDC00 && second < 0xE000) {
        code = 0x10000 + ((code - 0xD800) << 10) + (second - 0xDC00);
        reader->at += 6;
    }
    *to = put_letter(*to, code);
    return code != 0;
}

static char *read_string(reader_t *reader)
{
    if (!take(reader, '"'))
        return NULL;
    const char *end = reader->at;
    while (*end && *end != '"')
        end += end[0] == '\\' && end[1] ? 2 : 1;
    char *text = *end ? malloc((size_t)(end - reader->at) + 1) : NULL, *to = text;
    while (text && reader->at < end) {
        if (*reader->at != '\\') {
            *to++ = *reader->at++;
            continue;
        }
        reader->at++;
        if (!read_escape(reader, &to)) {
            free(text);
            text = NULL;
        }
    }
    if (text)
        *to = 0;
    reader->at = *end ? end + 1 : end;
    return text;
}

static bool read_plain(reader_t *reader, json_t *item)
{
    size_t length = strcspn(reader->at, " \t\r\n,]}");
    const char *at = reader->at;
    bool word = (length == 4 && (!strncmp(at, "true", 4) || !strncmp(at, "null", 4))) || (length == 5 && !strncmp(at, "false", 5));
    if (!length || (!word && strspn(at, "+-.0123456789eE") != length))
        return false;
    item->kind = word ? WORD : NUMBER;
    item->text = malloc(length + 1);
    if (!item->text)
        return false;
    memcpy(item->text, at, length);
    item->text[length] = 0;
    reader->at += length;
    return true;
}

static bool read_items(reader_t *reader, json_t *parent, char end)
{
    json_t **last = &parent->first;
    reader->at++;
    if (take(reader, end))
        return true;
    do {
        char *name = NULL;
        if (parent->kind == OBJECT) {
            name = read_string(reader);
            if (!name || !take(reader, ':')) {
                free(name);
                return false;
            }
        }
        bool good = read_value(reader, last);
        if (*last)
            (*last)->name = name;
        else
            free(name);
        if (!good)
            return false;
        last = &(*last)->next;
    } while (take(reader, ','));
    return take(reader, end);
}

static bool read_value(reader_t *reader, json_t **value)
{
    json_t *item = calloc(1, sizeof *item);
    *value = item;
    if (!item || reader->depth == DEEPEST)
        return false;
    skip_space(reader);
    char letter = *reader->at;
    if (letter == '"') {
        item->kind = TEXT;
        item->text = read_string(reader);
        return item->text != NULL;
    }
    if (letter != '{' && letter != '[')
        return read_plain(reader, item);
    item->kind = letter == '{' ? OBJECT : LIST;
    reader->depth++;
    bool good = read_items(reader, item, letter == '{' ? '}' : ']');
    reader->depth--;
    return good;
}

json_t *json_read(const char *path)
{
    size_t size = 0;
    char *data = path ? disk_read(path, &size) : NULL;
    json_t *json = NULL;
    if (!data)
        return NULL;
    reader_t reader = {data + (strncmp(data, "\xEF\xBB\xBF", 3) ? 0 : 3), 0};
    bool good = read_value(&reader, &json);
    skip_space(&reader);
    if (!good || reader.at != data + size) {
        json_free(json);
        json = NULL;
    }
    free(data);
    return json;
}

void json_free(json_t *json)
{
    while (json) {
        json_t *next = json->next;
        json_free(json->first);
        free(json->name);
        free(json->text);
        free(json);
        json = next;
    }
}

const json_t *json_find(const json_t *object, const char *name)
{
    const json_t *item = object && object->kind == OBJECT && name ? object->first : NULL;
    while (item && strcmp(item->name, name))
        item = item->next;
    return item;
}

const json_t *json_first(const json_t *list_or_object)
{
    return list_or_object ? list_or_object->first : NULL;
}

const json_t *json_next(const json_t *item)
{
    return item ? item->next : NULL;
}

const char *json_name(const json_t *item)
{
    return item ? item->name : NULL;
}

const char *json_text(const json_t *item, const char *otherwise)
{
    return item && item->kind == TEXT ? item->text : otherwise;
}

uint32_t json_number(const json_t *item, uint32_t otherwise)
{
    if (!item || (item->kind != TEXT && item->kind != NUMBER))
        return otherwise;
    const char *text = item->text;
    bool hexadecimal = text[0] == '0' && (text[1] == 'x' || text[1] == 'X');
    const char *digits = hexadecimal ? text + 2 : text;
    if (!*digits || digits[strspn(digits, hexadecimal ? "0123456789abcdefABCDEF" : "0123456789")])
        return otherwise;
    unsigned long long value = strtoull(digits, NULL, hexadecimal ? 16 : 10);
    return value > UINT32_MAX ? otherwise : (uint32_t)value;
}
