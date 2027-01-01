#include "mods.h"

#include <string.h>

#include "log.h"
#include "mod_files.h"
#include "options.h"
#include "texture_file.h"

#define ARCHIVE "data.csa"
#define MAGIC "GEEK"
#define HEADER 20
#define DATA_PLACE 8
#define COUNT_PLACE 16
#define ENTRY 0x88
#define ENTRY_SIZE 4
#define ENTRY_NAME 8
#define NAME_LENGTH (ENTRY - ENTRY_NAME)
#define FOLDER "Data\\"
#define MOST_ENTRIES 200000
#define LARGEST_ARCHIVE 0x7FFFFFFF
#define STEP 16
#define WORDS_HEADER 16
#define WORDS_NUMBERS 8
#define LONGEST_TEXT 8000
#define LONGEST_LOG 200
#define BLAME_MS 2000

typedef struct {
    const char *name;
    int number;
} known_t;

typedef struct {
    char name[NAME_LENGTH];
    char *path;
    Uint32 size;
    int mod, number;
} file_t;

typedef struct {
    Uint32 place, size;
    const char *path;
    Uint32 from;
    int file;
} piece_t;

typedef struct opened {
    struct opened *next;
    SDL_IOStream *stream;
    Uint32 handle, at;
    int piece;
} opened_t;

typedef struct {
    char *key, *text;
    char language[4];
} text_t;

typedef struct {
    char ending[8];
    Uint32 highest;
} version_t;

static mod_t mods[MODS];
static int mod_count, mod_now;
static char mods_folder[MOD_PATH], archive_path[MOD_PATH];
static SDL_IOStream *archive;
static Uint32 archive_size;
static Uint8 *head;
static Uint32 head_size, entry_count, whole;
static known_t *known;
static file_t *files;
static int file_count, files_size;
static piece_t *pieces;
static int piece_count;
static text_t *texts;
static int text_count, texts_size;
static opened_t *opened;
static SDL_Mutex *lock;
static int last_file = -1;
static Uint64 last_time;

static Uint32 number_at(const Uint8 *place)
{
    Uint32 number;
    memcpy(&number, place, sizeof number);
    return SDL_Swap32LE(number);
}

static void put_number(Uint8 *place, Uint32 number)
{
    number = SDL_Swap32LE(number);
    memcpy(place, &number, sizeof number);
}

static const char *plain_name(const char *name)
{
    const char *mark = SDL_max(strrchr(name, '\\'), strrchr(name, '/'));
    return mark ? mark + 1 : name;
}

static const char *ending_of(const char *name)
{
    const char *ending = strrchr(name, '.');
    return ending ? ending + 1 : "";
}

static int SDLCALL by_name(const void *a, const void *b)
{
    return SDL_strcasecmp(((const known_t *)a)->name, ((const known_t *)b)->name);
}

static bool room(void **list, int count, int *size, size_t each)
{
    if (count < *size)
        return true;
    int wanted = *size ? *size * 2 : 64;
    void *more = SDL_realloc(*list, (size_t)wanted * each);
    if (!more)
        return false;
    *list = more;
    *size = wanted;
    return true;
}

static bool read_list(void)
{
    Uint8 header[HEADER];
    archive = SDL_IOFromFile(archive_path, "rb");
    Sint64 size = archive ? SDL_GetIOSize(archive) : 0;
    if (size > LARGEST_ARCHIVE || !archive || SDL_ReadIO(archive, header, sizeof header) != sizeof header || memcmp(header, MAGIC, 4))
        return false;
    archive_size = (Uint32)size;
    entry_count = number_at(header + COUNT_PLACE);
    if (!entry_count || entry_count > MOST_ENTRIES || HEADER + (Sint64)entry_count * ENTRY > size)
        return false;
    head_size = HEADER + entry_count * ENTRY;
    head = SDL_malloc(head_size);
    known = SDL_malloc(entry_count * sizeof *known);
    if (!head || !known)
        return false;
    memcpy(head, header, sizeof header);
    if (SDL_ReadIO(archive, head + HEADER, head_size - HEADER) != head_size - HEADER)
        return false;
    for (Uint32 i = 0; i < entry_count; i++) {
        Uint8 *entry = head + HEADER + i * ENTRY;
        entry[ENTRY - 1] = 0;
        known[i] = (known_t){plain_name((const char *)entry + ENTRY_NAME), (int)i};
    }
    SDL_qsort(known, entry_count, sizeof *known, by_name);
    return true;
}

static int find_entry(const char *name)
{
    known_t wanted = {name, 0};
    const known_t *found = SDL_bsearch(&wanted, known, entry_count, sizeof *known, by_name);
    return found ? found->number : -1;
}

static Uint32 highest_version(const char *ending)
{
    static version_t versions[16];
    static int count;
    for (int i = 0; i < count; i++)
        if (!SDL_strcasecmp(versions[i].ending, ending))
            return versions[i].highest;
    Uint32 highest = 0;
    for (Uint32 i = 0; i < entry_count; i++) {
        const Uint8 *entry = head + HEADER + i * ENTRY;
        Uint8 start[4];
        if (!SDL_strcasecmp(ending_of((const char *)entry + ENTRY_NAME), ending) && SDL_SeekIO(archive, number_at(entry), SDL_IO_SEEK_SET) >= 0 &&
            SDL_ReadIO(archive, start, sizeof start) == sizeof start)
            highest = SDL_max(highest, number_at(start));
    }
    if (count < (int)SDL_arraysize(versions)) {
        SDL_strlcpy(versions[count].ending, ending, sizeof versions[count].ending);
        versions[count++].highest = highest;
    }
    return highest;
}

static const char *problem_of_sound(const Uint8 *data, size_t size)
{
    bool has_format = false;
    if (size < 12 || memcmp(data, "RIFF", 4) || memcmp(data + 8, "WAVE", 4))
        return "it is no WAV file";
    for (size_t at = 12; at + 8 <= size;) {
        Uint32 length = number_at(data + at + 4);
        const Uint8 *part = data + at + 8;
        if (length > size - at - 8)
            return "it ends too early";
        if (!memcmp(data + at, "fmt ", 4) && length >= 16) {
            Uint32 kind = number_at(part) & 0xFFFF, channels = number_at(part) >> 16;
            if ((kind != 1 && kind != 2) || !channels || channels > 2)
                return "it has to be PCM or MS ADPCM with one or two channels";
            has_format = true;
        }
        if (!memcmp(data + at, "data", 4))
            return has_format && length ? NULL : "it has no sound";
        at += 8 + (size_t)length + (length & 1);
    }
    return "it has no sound";
}

static const char *problem_of(const char *name, const char *path, Sint64 size, int number)
{
    const char *ending = ending_of(name), *problem = NULL;
    size_t loaded;
    if (strlen(name) + sizeof FOLDER > NAME_LENGTH)
        return "its name is too long";
    if (size < 4 || size > LARGEST_ARCHIVE / 4)
        return size < 4 ? "it is empty" : "it is too large";
    if ((!SDL_strcasecmp(ending, "ter") || !SDL_strcasecmp(ending, "tei")) && (number < 0 || size != (Sint64)number_at(head + HEADER + (Uint32)number * ENTRY + ENTRY_SIZE)))
        return "it has another size than the one of the game";
    Uint8 *data = SDL_LoadFile(path, &loaded);
    if (!data)
        return "it cannot be read";
    if (!SDL_strcasecmp(ending, "wav"))
        problem = problem_of_sound(data, loaded);
    else if (SDL_strcasecmp(ending, "tga")) {
        texture_file_t texture;
        Uint32 version = number_at(data);
        if (!version || version > highest_version(ending))
            problem = "this game cannot read its format";
        else if (!SDL_strcasecmp(ending, "pte") && !texture_file_find(data, loaded, &texture))
            problem = "it holds no DDS picture";
    }
    SDL_free(data);
    return problem;
}

static char *cut(char *text)
{
    while (*text == ' ' || *text == '\t')
        text++;
    size_t length = strlen(text);
    while (length && (text[length - 1] == ' ' || text[length - 1] == '\t'))
        text[--length] = 0;
    return text;
}

static void read_marks(char *text)
{
    char *to = text;
    for (; *text; text++) {
        if (text[0] == '\\' && text[1] == 'n') {
            *to++ = '\n';
            text++;
        } else {
            *to++ = *text;
        }
    }
    *to = 0;
}

static void take_texts(const char *path)
{
    char *whole_text = SDL_LoadFile(path, NULL), *rest = NULL, language[4] = "";
    int before = text_count;
    if (!whole_text)
        return;
    char *start = memcmp(whole_text, "\xEF\xBB\xBF", 3) ? whole_text : whole_text + 3;
    for (char *line = SDL_strtok_r(start, "\r\n", &rest); line; line = SDL_strtok_r(NULL, "\r\n", &rest)) {
        line = cut(line);
        char *mark = strchr(line, '=');
        if (*line == '[' && strlen(line) == 4 && line[3] == ']') {
            SDL_strlcpy(language, line + 1, 3);
            continue;
        }
        if (*line == '#' || !mark || !room((void **)&texts, text_count, &texts_size, sizeof *texts))
            continue;
        *mark = 0;
        text_t *text = &texts[text_count++];
        text->key = SDL_strdup(cut(line));
        text->text = SDL_strdup(cut(mark + 1));
        SDL_strlcpy(text->language, language, sizeof text->language);
        if (!text->key || !text->text || strlen(text->text) > LONGEST_TEXT)
            text_count--;
        else
            read_marks(text->text);
    }
    SDL_free(whole_text);
    log_line("mods: %d texts of %s", text_count - before, mods[mod_now].name);
}

static file_t *file_named(const char *name)
{
    for (int i = 0; i < file_count; i++)
        if (!SDL_strcasecmp(files[i].name, name))
            return &files[i];
    return NULL;
}

static void take(void *data, const char *name, const char *path, Sint64 size)
{
    (void)data;
    if (!SDL_strcasecmp(name, MOD_TEXTS)) {
        take_texts(path);
        return;
    }
    if (!mods_knows_kind(name))
        return;
    int number = find_entry(name);
    const char *problem = problem_of(name, path, size, number);
    if (problem) {
        log_line("mods: %s of %s is left out, %s", name, mods[mod_now].name, problem);
        return;
    }
    char *kept = SDL_strdup(path);
    file_t *file = file_named(name);
    if (!kept || (!file && !room((void **)&files, file_count, &files_size, sizeof *files))) {
        SDL_free(kept);
        return;
    }
    if (file) {
        log_line("mods: %s of %s counts, not the one of %s", name, mods[mod_now].name, mods[file->mod].name);
        SDL_free(file->path);
    } else {
        file = &files[file_count++];
        SDL_strlcpy(file->name, name, sizeof file->name);
    }
    file->path = kept;
    file->size = (Uint32)size;
    file->mod = mod_now;
    file->number = number;
    if (file_count < LONGEST_LOG)
        log_line("mods: %s of %s %s", name, mods[mod_now].name, number < 0 ? "is new" : "replaces the one of the game");
}

static Uint32 rounded(Uint32 place)
{
    return (place + STEP - 1) / STEP * STEP;
}

static bool lay_out(void)
{
    Uint32 added = 0, start = archive_size, next;
    for (int i = 0; i < file_count; i++)
        added += files[i].number < 0;
    for (Uint32 i = 0; i < entry_count; i++)
        start = SDL_min(start, number_at(head + HEADER + i * ENTRY));
    Uint32 longer = rounded(added * ENTRY), size = head_size + added * ENTRY;
    Uint8 *larger = SDL_realloc(head, size);
    pieces = SDL_calloc((size_t)file_count + 2, sizeof *pieces);
    if (!larger || !pieces)
        return false;
    head = larger;
    memset(head + head_size, 0, size - head_size);
    for (Uint32 i = 0; i < entry_count; i++)
        put_number(head + HEADER + i * ENTRY, number_at(head + HEADER + i * ENTRY) + longer);
    head_size = size;
    pieces[0] = (piece_t){0, head_size, NULL, 0, -1};
    pieces[1] = (piece_t){start + longer, archive_size - start, archive_path, start, -1};
    piece_count = 2;
    next = rounded(archive_size + longer);
    for (int i = 0; i < file_count; i++) {
        file_t *file = &files[i];
        if ((Sint64)next + file->size > LARGEST_ARCHIVE)
            return false;
        if (file->number < 0) {
            file->number = (int)entry_count++;
            SDL_snprintf((char *)head + HEADER + (Uint32)file->number * ENTRY + ENTRY_NAME, NAME_LENGTH, FOLDER "%s", file->name);
        }
        Uint8 *entry = head + HEADER + (Uint32)file->number * ENTRY;
        put_number(entry, next);
        put_number(entry + ENTRY_SIZE, file->size);
        pieces[piece_count++] = (piece_t){next, file->size, file->path, 0, i};
        next = rounded(next + file->size);
    }
    whole = next;
    put_number(head + DATA_PLACE, number_at(head + DATA_PLACE) + longer);
    put_number(head + COUNT_PLACE, entry_count);
    return true;
}

bool mods_load(const char *game)
{
    static bool tried, there;
    if (tried)
        return there;
    tried = true;
    if (options.original)
        return false;
    SDL_snprintf(mods_folder, sizeof mods_folder, "%s/" MODS_FOLDER, game);
    SDL_snprintf(archive_path, sizeof archive_path, "%s/" ARCHIVE, game);
    mod_count = mods_find(mods_folder, mods);
    if (!mod_count)
        return false;
    lock = SDL_CreateMutex();
    if (!read_list()) {
        log_line("mods: %s cannot be read, so there are none", archive_path);
        return false;
    }
    for (mod_now = 0; mod_now < mod_count; mod_now++) {
        if (mods[mod_now].state == MOD_ON)
            mods_each_file(mods_folder, mods[mod_now].name, take, NULL);
        else
            log_line("mods: %s is %s", mods[mod_now].name, mods[mod_now].state == MOD_BROKEN ? "left out, the game stopped while it read it" : "switched off");
    }
    SDL_CloseIO(archive);
    there = file_count && lay_out();
    log_line("mods: %d files and %d texts in use%s", there ? file_count : 0, text_count, file_count && !there ? ", the files do not fit" : "");
    return there;
}

void mods_open(Uint32 handle, const char *path)
{
    if (SDL_strcasecmp(plain_name(path), ARCHIVE) || !mods_load("."))
        return;
    opened_t *new_one = SDL_calloc(1, sizeof *new_one);
    if (!new_one)
        log_fatal("no memory for %s", path);
    new_one->handle = handle;
    new_one->piece = -1;
    SDL_LockMutex(lock);
    new_one->next = opened;
    opened = new_one;
    SDL_UnlockMutex(lock);
}

static opened_t *opened_as(Uint32 handle)
{
    SDL_LockMutex(lock);
    opened_t *found = opened;
    while (found && found->handle != handle)
        found = found->next;
    SDL_UnlockMutex(lock);
    return found;
}

bool mods_have(Uint32 handle)
{
    return opened && opened_as(handle);
}

static int piece_at(Uint32 at)
{
    int low = 0, high = piece_count - 1;
    while (low < high) {
        int middle = (low + high + 1) / 2;
        if (pieces[middle].place <= at)
            low = middle;
        else
            high = middle - 1;
    }
    return low;
}

static void read_piece(opened_t *from, int number, Uint32 inside, Uint8 *to, Uint32 size)
{
    const piece_t *piece = &pieces[number];
    if (!piece->path) {
        memcpy(to, head + inside, size);
        return;
    }
    if (from->piece != number) {
        if (from->stream)
            SDL_CloseIO(from->stream);
        from->stream = SDL_IOFromFile(piece->path, "rb");
        from->piece = number;
    }
    size_t got = 0;
    if (from->stream && SDL_SeekIO(from->stream, (Sint64)piece->from + inside, SDL_IO_SEEK_SET) >= 0)
        got = SDL_ReadIO(from->stream, to, size);
    memset(to + got, 0, size - got);
    if (piece->file >= 0) {
        last_file = piece->file;
        last_time = SDL_GetTicks();
    }
}

Uint32 mods_read(Uint32 handle, void *to, Uint32 size)
{
    opened_t *from = opened_as(handle);
    Uint8 *place = to;
    Uint32 left = from && from->at < whole ? SDL_min(size, whole - from->at) : 0, got = left;
    while (left) {
        int number = piece_at(from->at);
        Uint32 inside = from->at - pieces[number].place, part;
        if (inside < pieces[number].size) {
            part = SDL_min(left, pieces[number].size - inside);
            read_piece(from, number, inside, place, part);
        } else {
            part = SDL_min(left, (number + 1 < piece_count ? pieces[number + 1].place : whole) - from->at);
            memset(place, 0, part);
        }
        from->at += part;
        place += part;
        left -= part;
    }
    return got;
}

Sint64 mods_seek(Uint32 handle, Sint64 distance, SDL_IOWhence from)
{
    opened_t *file = opened_as(handle);
    Sint64 place = distance + (from == SDL_IO_SEEK_CUR ? file->at : from == SDL_IO_SEEK_END ? whole : 0);
    if (place < 0 || place > LARGEST_ARCHIVE)
        return -1;
    file->at = (Uint32)place;
    return place;
}

void mods_close(Uint32 handle)
{
    SDL_LockMutex(lock);
    for (opened_t **place = &opened; *place; place = &(*place)->next) {
        opened_t *found = *place;
        if (found->handle != handle)
            continue;
        *place = found->next;
        if (found->stream)
            SDL_CloseIO(found->stream);
        SDL_free(found);
        break;
    }
    SDL_UnlockMutex(lock);
}

static const text_t *text_for(const Uint8 *key, Uint32 length, const char *language)
{
    for (int i = text_count - 1; i >= 0; i--)
        if (strlen(texts[i].key) == length && !memcmp(texts[i].key, key, length) && (!texts[i].language[0] || !SDL_strcasecmp(texts[i].language, language)))
            return &texts[i];
    return NULL;
}

Uint8 *mods_change_texts(Uint8 *data, size_t *size, const char *language)
{
    size_t at = WORDS_HEADER, more = 0, used = WORDS_HEADER;
    for (int i = 0; i < text_count; i++)
        more += strlen(texts[i].text);
    Uint8 *changed = data && text_count && *size > WORDS_HEADER ? SDL_malloc(*size + more) : NULL;
    if (!changed)
        return data;
    memcpy(changed, data, WORDS_HEADER);
    while (at + WORDS_NUMBERS + sizeof(Uint32) <= *size) {
        size_t key_at = at + WORDS_NUMBERS;
        Uint32 key_length = number_at(data + key_at);
        size_t text_at = key_at + sizeof key_length + key_length;
        if (key_length > *size || text_at + sizeof(Uint32) > *size)
            break;
        Uint32 length = number_at(data + text_at);
        size_t end = text_at + sizeof length + length;
        if (length > *size || end > *size)
            break;
        const text_t *text = text_for(data + key_at + sizeof key_length, key_length, language);
        Uint32 new_length = text ? (Uint32)strlen(text->text) : length;
        if (used + (text_at - at) + sizeof new_length + new_length > *size + more)
            break;
        memcpy(changed + used, data + at, text_at - at);
        used += text_at - at;
        put_number(changed + used, new_length);
        used += sizeof new_length;
        memcpy(changed + used, text ? (const Uint8 *)text->text : data + text_at + sizeof length, new_length);
        used += new_length;
        at = end;
    }
    if (used + (*size - at) <= *size + more) {
        memcpy(changed + used, data + at, *size - at);
        used += *size - at;
    }
    SDL_free(data);
    *size = used;
    return changed;
}

void mods_blame(void)
{
    if (last_file < 0 || SDL_GetTicks() - last_time > BLAME_MS)
        return;
    const file_t *file = &files[last_file];
    mods[file->mod].state = MOD_BROKEN;
    log_line("mods: the game stopped while it read %s of %s, which is left out from now on", file->name, mods[file->mod].name);
    mods_keep(mods_folder, mods, mod_count);
}
