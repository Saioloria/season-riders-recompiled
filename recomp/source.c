#include "source.h"

#include <string.h>

#include "cabinet.h"
#include "digest.h"
#include "files.h"
#include "inflate.h"

#define INIT "init.txt"
#define TEXTS "Word.pxw"
#define HELP "Help.mht"
#define DIRECT3D "d3dx9_28.dll"
#define DIRECT3D_CABINET "dec20052.cab"
#define SECTOR 2048
#define FOLDERS 512
#define PART (1u << 20)
#define SPACE (2ull << 30)
#define END_SIZE 22
#define LONGEST_COMMENT 65535
#define END_MARK 0x06054B50u
#define ENTRY_MARK 0x02014B50u
#define FILE_MARK 0x04034B50u
#define ZIP_PART 0.35f
#define ISO_PART 0.55f

typedef struct {
    const source_t *job;
    char *temporary, *target, *installer;
    problem_t *problem;
    float done;
} work_t;

typedef struct {
    char name[256];
    uint32_t sector, size;
    bool folder;
} iso_file_t;

typedef struct {
    SDL_IOStream *in, *out;
    uint64_t left, written, size;
    uint32_t sum;
    work_t *work;
    float from, part;
} pipe_t;

static const struct {
    const char *group, *language;
} languages[] = {{"DataEnglish", "en"}, {"DataGerman", "de"}, {"DataSwedish", "sv"}, {"DataNorwegian", "no"}, {"DataFinnish", "fi"}, {"DataCzech", "cs"}, {"DataHungarian", "hu"}};

static void step(work_t *work, float part)
{
    if (work->job->progress)
        work->job->progress(SDL_clamp(part, 0.0f, 1.0f), work->job->data);
}

static bool copy_range(work_t *work, SDL_IOStream *in, uint64_t place, uint64_t size, const char *path, float from, float part)
{
    uint8_t *data = SDL_malloc(PART);
    SDL_IOStream *out = data && files_make_parent(path) ? SDL_IOFromFile(path, "wb") : NULL;
    bool ok = out && SDL_SeekIO(in, (Sint64)place, SDL_IO_SEEK_SET) == (Sint64)place;
    for (uint64_t done = 0; ok && done < size && !known_stopped();) {
        size_t now = (size_t)SDL_min(size - done, PART);
        ok = SDL_ReadIO(in, data, now) == now && SDL_WriteIO(out, data, now) == now;
        done += now;
        step(work, from + part * (float)done / (float)size);
    }
    ok = SDL_CloseIO(out) && ok && !known_stopped();
    SDL_free(data);
    return ok || known_problem(work->problem, "broken", "%s cannot be copied: %s", files_name(path), SDL_GetError());
}

static bool read_folder(SDL_IOStream *image, uint32_t sector, uint32_t size, bool (*visit)(const iso_file_t *file, void *data), void *data)
{
    uint8_t *list = size < (16u << 20) ? SDL_malloc(size + 1) : NULL;
    bool more = list && SDL_SeekIO(image, (Sint64)sector * SECTOR, SDL_IO_SEEK_SET) >= 0 && SDL_ReadIO(image, list, size) == size;
    for (uint32_t at = 0; more && at < size;) {
        uint32_t length = list[at];
        if (!length) {
            at = (at / SECTOR + 1) * SECTOR;
            continue;
        }
        iso_file_t file = {0};
        const uint8_t *entry = list + at;
        if (length < 34 || at + length > size || 33u + entry[32] > length)
            break;
        at += length;
        if (entry[32] == 1 && entry[33] < 2)
            continue;
        memcpy(file.name, entry + 33, entry[32]);
        file.name[strcspn(file.name, ";")] = 0;
        for (size_t end = strlen(file.name); end && file.name[end - 1] == '.';)
            file.name[--end] = 0;
        file.sector = files_number(entry + 2, 4);
        file.size = files_number(entry + 10, 4);
        file.folder = entry[25] & 2;
        more = visit(&file, data);
    }
    SDL_free(list);
    return more;
}

typedef struct {
    iso_file_t parts[32], direct3d, direct3d_folder;
    int count;
    bool header;
} iso_t;

static bool is_part(const char *name)
{
    int number, end = 0;
    return !SDL_strcasecmp(name, "data1.hdr") || (SDL_sscanf(name, "%*4[dataDATA]%d%n", &number, &end) == 1 && end && !SDL_strcasecmp(name + end, ".cab"));
}

static bool take_root(const iso_file_t *file, void *data)
{
    iso_t *iso = data;
    if (file->folder && !SDL_strcasecmp(file->name, "directx"))
        iso->direct3d_folder = *file;
    else if (!file->folder && is_part(file->name) && iso->count < (int)SDL_arraysize(iso->parts))
        iso->parts[iso->count++] = *file;
    iso->header |= !SDL_strcasecmp(file->name, "data1.hdr");
    return true;
}

static bool take_direct3d(const iso_file_t *file, void *data)
{
    if (!SDL_strcasecmp(file->name, DIRECT3D_CABINET))
        ((iso_t *)data)->direct3d = *file;
    return true;
}

static void expand_direct3d(work_t *work, const char *cabinet)
{
#ifdef _WIN32
    char *choice = files_path("-F:%s", DIRECT3D), *folder = files_path("%s/direct3d", work->temporary), *made = files_path("%s/" DIRECT3D, folder);
    char *program = files_path("%s/System32/expand.exe", SDL_getenv("SystemRoot") ? SDL_getenv("SystemRoot") : "C:/Windows");
    const char *arguments[] = {program, cabinet, choice, folder, NULL};
    SDL_CreateDirectory(folder);
    SDL_PropertiesID wanted = SDL_CreateProperties();
    SDL_SetPointerProperty(wanted, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)arguments);
    SDL_SetNumberProperty(wanted, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_NULL);
    SDL_SetBooleanProperty(wanted, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, true);
    SDL_Process *process = SDL_CreateProcessWithProperties(wanted);
    SDL_DestroyProperties(wanted);
    if (process)
        SDL_WaitProcess(process, true, NULL);
    SDL_DestroyProcess(process);
    if (files_exist(made)) {
        char *place = files_path("%s/" DIRECT3D, work->target);
        SDL_RenamePath(made, place);
        SDL_free(place);
    }
    SDL_free(choice);
    SDL_free(folder);
    SDL_free(made);
    SDL_free(program);
#else
    (void)work;
    (void)cabinet;
#endif
}

static bool extract(work_t *work, cabinet_t *cabinet, int file, const char *format, ...)
{
    char name[512];
    va_list arguments;
    va_start(arguments, format);
    SDL_vsnprintf(name, sizeof name, format, arguments);
    va_end(arguments);
    char *path = files_path("%s/%s", work->target, name);
    bool ok = cabinet_extract(cabinet, file, path);
    SDL_free(path);
    return ok || known_problem(work->problem, "broken", "%s", cabinet_problem(cabinet));
}

static bool extract_one(work_t *work, cabinet_t *cabinet, const char *name)
{
    int found = -1, times = 0;
    for (int i = 0; i < cabinet_count(cabinet); i++) {
        if (SDL_strcasecmp(cabinet_name(cabinet, i), name))
            continue;
        found = i;
        times++;
    }
    if (times != 1)
        return known_problem(work->problem, "broken", "expected %s once in the installer, found it %d times", name, times);
    return extract(work, cabinet, found, "%s", name);
}

static void icon_name(const char *folder, char *name, size_t size)
{
    char *path = files_path("%s/" INIT, folder), *text = files_read(path, NULL), *rest = text;
    name[0] = 0;
    for (char *line; text && !name[0] && (line = SDL_strtok_r(rest, "\r\n", &rest)) != NULL;) {
        while (*line == ' ' || *line == '\t')
            line++;
        size_t length = strlen(line);
        while (length && (line[length - 1] == ' ' || line[length - 1] == '\t'))
            line[--length] = 0;
        if (length > 4 && !SDL_strcasecmp(line + length - 4, ".ico") && !strpbrk(line, "/\\:"))
            SDL_strlcpy(name, line, size);
    }
    SDL_free(text);
    SDL_free(path);
}

static bool extract_languages(work_t *work, cabinet_t *cabinet)
{
    static const char *const files[] = {TEXTS, HELP};
    for (size_t i = 0; i < SDL_arraysize(languages); i++) {
        int first, last;
        if (!cabinet_group(cabinet, languages[i].group, &first, &last))
            continue;
        for (int file = first; file <= last; file++)
            for (size_t k = 0; k < SDL_arraysize(files); k++)
                if (!SDL_strcasecmp(cabinet_name(cabinet, file), files[k]) && !extract(work, cabinet, file, "languages/%s/%s", languages[i].language, files[k]))
                    return false;
    }
    for (size_t k = 0; k < SDL_arraysize(files); k++) {
        char *from = files_path("%s/languages/en/%s", work->target, files[k]), *to = files_path("%s/Data/%s", work->target, files[k]);
        bool ok = !files_exist(from) || files_copy(from, to);
        SDL_free(from);
        SDL_free(to);
        if (!ok)
            return known_problem(work->problem, "broken", "%s cannot be copied: %s", files[k], SDL_GetError());
    }
    return true;
}

static bool unpack_installer(work_t *work, const char *folder)
{
    char icon[128];
    cabinet_t *cabinet = cabinet_open(folder);
    bool ok = !cabinet_problem(cabinet)[0] || known_problem(work->problem, "broken", "%s", cabinet_problem(cabinet));
    ok = ok && extract_one(work, cabinet, SOURCE_EXE) && extract_one(work, cabinet, SOURCE_ARCHIVE);
    step(work, work->done + (1.0f - work->done) * 0.8f);
    ok = ok && extract_one(work, cabinet, INIT);
    icon_name(work->target, icon, sizeof icon);
    for (int i = 0; ok && icon[0] && i < cabinet_count(cabinet); i++)
        if (!SDL_strcasecmp(cabinet_name(cabinet, i), icon))
            ok = extract(work, cabinet, i, "%s", icon);
    ok = ok && extract_languages(work, cabinet);
    cabinet_close(cabinet);
    return ok;
}

static bool unpack_image(work_t *work, const char *path)
{
    uint8_t start[SECTOR];
    iso_t iso = {0};
    SDL_IOStream *image = SDL_IOFromFile(path, "rb");
    if (!image || SDL_SeekIO(image, 16 * SECTOR, SDL_IO_SEEK_SET) < 0 || SDL_ReadIO(image, start, sizeof start) != sizeof start || memcmp(start, "\1CD001", 6)) {
        SDL_CloseIO(image);
        return known_problem(work->problem, "broken", "the image is not an ISO 9660 image with 2048-byte sectors");
    }
    bool ok = read_folder(image, files_number(start + 158, 4), files_number(start + 166, 4), take_root, &iso);
    if (!ok)
        known_problem(work->problem, "broken", "the image ends in the middle of its list of files");
    else if (!iso.header)
        ok = known_problem(work->problem, "nothing", "no installer (data1.hdr) in %s", files_name(path));
    uint64_t whole = 1, done = 0;
    for (int i = 0; i < iso.count; i++)
        whole += iso.parts[i].size;
    float part = (1.0f - work->done) * ISO_PART;
    for (int i = 0; ok && i < iso.count; i++) {
        char name[64];
        SDL_strlcpy(name, iso.parts[i].name, sizeof name);
        SDL_strlwr(name);
        char *to = files_path("%s/%s", work->installer, name);
        ok = copy_range(work, image, (uint64_t)iso.parts[i].sector * SECTOR, iso.parts[i].size, to, work->done + part * (float)done / (float)whole, part * (float)iso.parts[i].size / (float)whole);
        done += iso.parts[i].size;
        SDL_free(to);
    }
    work->done += part;
    ok = ok && unpack_installer(work, work->installer);
    if (ok && iso.direct3d_folder.size && read_folder(image, iso.direct3d_folder.sector, iso.direct3d_folder.size, take_direct3d, &iso) && iso.direct3d.size) {
        char *cabinet = files_path("%s/direct3d.cab", work->temporary);
        if (copy_range(work, image, (uint64_t)iso.direct3d.sector * SECTOR, iso.direct3d.size, cabinet, 0.99f, 0.0f))
            expand_direct3d(work, cabinet);
        SDL_free(cabinet);
    }
    SDL_CloseIO(image);
    return ok;
}

static bool copy_game(work_t *work, const char *archive)
{
    char icon[128];
    char *folder = SDL_strdup(archive);
    folder[SDL_max(files_name(archive) - archive - 1, 0)] = 0;
    icon_name(folder, icon, sizeof icon);
    const char *const names[] = {SOURCE_ARCHIVE, INIT, "Data/" TEXTS, "Data/" HELP, icon};
    bool ok = true;
    for (size_t i = 0; ok && i < SDL_arraysize(names); i++) {
        char *from = files_path("%s/%s", folder, names[i]), *to = files_path("%s/%s", work->target, names[i]);
        if (names[i][0] && files_exist(from))
            ok = files_copy(from, to) || known_problem(work->problem, "broken", "%s cannot be copied: %s", names[i], SDL_GetError());
        SDL_free(from);
        SDL_free(to);
    }
    SDL_free(folder);
    return ok;
}

static bool place_exe(work_t *work, const char *exe)
{
    char engine[16];
    bool patched, ok = true;
    if (!exe)
        return true;
    if (!known_exe(work->job->config, exe, engine, sizeof engine, &patched, work->problem))
        return false;
    char *place = files_path("%s/%s", work->target, patched ? SOURCE_PATCHED_EXE : SOURCE_EXE);
    if (!files_exist(place))
        ok = files_copy(exe, place) || known_problem(work->problem, "broken", "%s cannot be copied: %s", SOURCE_EXE, SDL_GetError());
    SDL_free(place);
    return ok;
}

static bool unpack_folder(work_t *work, const char *folder)
{
    char *image = files_find(folder, "*.iso"), *header = files_find(folder, "data1.hdr"), *archive = files_find(folder, SOURCE_ARCHIVE), *exe = files_find(folder, SOURCE_EXE);
    bool ok = false;
    if (image) {
        ok = unpack_image(work, image);
    } else if (header) {
        char *place = SDL_strdup(header), *cabinet = files_find(folder, DIRECT3D_CABINET);
        place[SDL_max(files_name(header) - header - 1, 0)] = 0;
        ok = unpack_installer(work, place);
        if (ok && cabinet)
            expand_direct3d(work, cabinet);
        SDL_free(cabinet);
        SDL_free(place);
    } else if (archive) {
        ok = copy_game(work, archive);
    } else {
        known_problem(work->problem, "nothing", "no ISO, no installer (data1.hdr) and no " SOURCE_ARCHIVE " found");
    }
    ok = ok && place_exe(work, exe);
    SDL_free(image);
    SDL_free(header);
    SDL_free(archive);
    SDL_free(exe);
    return ok;
}

static size_t read_pipe(void *data, uint8_t *bytes, size_t size)
{
    pipe_t *pipe = data;
    size = SDL_ReadIO(pipe->in, bytes, (size_t)SDL_min(size, pipe->left));
    pipe->left -= size;
    return size;
}

static bool write_pipe(void *data, const uint8_t *bytes, size_t size)
{
    pipe_t *pipe = data;
    pipe->sum = crc32_add(pipe->sum, bytes, size);
    pipe->written += size;
    if (pipe->written % PART < size)
        step(pipe->work, pipe->from + pipe->part * (float)pipe->written / (float)SDL_max(pipe->size, 1));
    return !known_stopped() && SDL_WriteIO(pipe->out, bytes, size) == size;
}

static bool unpack_entry(work_t *work, SDL_IOStream *zip, const uint8_t *entry, const char *path)
{
    uint8_t head[30];
    pipe_t pipe = {.in = zip, .left = files_number(entry + 20, 4), .size = files_number(entry + 24, 4), .work = work, .part = files_number(entry + 24, 4) > PART * 8 ? ZIP_PART : 0.0f};
    uint32_t place = files_number(entry + 42, 4), method = files_number(entry + 10, 2);
    if (SDL_SeekIO(zip, place, SDL_IO_SEEK_SET) != (Sint64)place || SDL_ReadIO(zip, head, sizeof head) != sizeof head || files_number(head, 4) != FILE_MARK)
        return known_problem(work->problem, "broken", "%s in the ZIP is damaged", files_name(path));
    SDL_SeekIO(zip, files_number(head + 26, 2) + files_number(head + 28, 2), SDL_IO_SEEK_CUR);
    pipe.out = SDL_IOFromFile(path, "wb");
    bool ok = pipe.out != NULL;
    if (ok && method == 8) {
        flow_t flow = {read_pipe, write_pipe, &pipe};
        ok = inflate_stream(&flow);
    } else if (ok && !method) {
        uint8_t *part = SDL_malloc(PART);
        for (size_t size; ok && part && (size = read_pipe(&pipe, part, PART)) > 0;)
            ok = write_pipe(&pipe, part, size);
        SDL_free(part);
    } else {
        ok = false;
    }
    ok = SDL_CloseIO(pipe.out) && ok && pipe.written == pipe.size && pipe.sum == files_number(entry + 16, 4);
    work->done = SDL_max(work->done, pipe.part);
    return ok || known_problem(work->problem, "broken", "%s in the ZIP is damaged", files_name(path));
}

static uint8_t *read_zip_list(SDL_IOStream *zip, uint32_t *size, int *count)
{
    Sint64 whole = SDL_GetIOSize(zip), tail_size = SDL_min(whole, END_SIZE + LONGEST_COMMENT);
    uint8_t *tail = whole >= END_SIZE ? SDL_malloc((size_t)tail_size) : NULL, *list = NULL;
    if (tail && SDL_SeekIO(zip, whole - tail_size, SDL_IO_SEEK_SET) >= 0 && SDL_ReadIO(zip, tail, (size_t)tail_size) == (size_t)tail_size) {
        for (Sint64 at = tail_size - END_SIZE; at >= 0 && !list; at--) {
            if (files_number(tail + at, 4) != END_MARK)
                continue;
            uint32_t place = files_number(tail + at + 16, 4);
            *size = files_number(tail + at + 12, 4);
            *count = (int)files_number(tail + at + 10, 2);
            list = *size < (64u << 20) ? SDL_malloc(*size + 1) : NULL;
            if (!list || SDL_SeekIO(zip, place, SDL_IO_SEEK_SET) != (Sint64)place || SDL_ReadIO(zip, list, *size) != *size) {
                SDL_free(list);
                list = NULL;
                break;
            }
        }
    }
    SDL_free(tail);
    return list;
}

static bool unpack_zip(work_t *work, const char *path)
{
    uint32_t size = 0;
    int count = 0;
    SDL_IOStream *zip = SDL_IOFromFile(path, "rb");
    uint8_t *list = zip ? read_zip_list(zip, &size, &count) : NULL;
    char *content = files_path("%s/zip", work->temporary);
    bool ok = list && SDL_CreateDirectory(content);
    if (!ok)
        known_problem(work->problem, "broken", "%s is not a ZIP that can be read", files_name(path));
    for (uint32_t i = 0, at = 0; ok && i < (uint32_t)count; i++) {
        const uint8_t *entry = list + at;
        char name[512] = "";
        if (at + 46 > size || files_number(entry, 4) != ENTRY_MARK || at + 46 + files_number(entry + 28, 2) > size) {
            ok = known_problem(work->problem, "broken", "the list of the ZIP is damaged");
            break;
        }
        size_t length = files_number(entry + 28, 2);
        memcpy(name, entry + 46, SDL_min(length, sizeof name - 1));
        at += 46 + (uint32_t)length + files_number(entry + 30, 2) + files_number(entry + 32, 2);
        const char *last = files_name(name);
        size_t end = strlen(last);
        if (strpbrk(last, ":") || (SDL_strcasecmp(last, SOURCE_EXE) && (end < 5 || SDL_strcasecmp(last + end - 4, ".iso"))))
            continue;
        char *to = files_path("%s/%s", content, last);
        ok = unpack_entry(work, zip, entry, to);
        SDL_free(to);
    }
    SDL_CloseIO(zip);
    SDL_free(list);
    ok = ok && unpack_folder(work, content);
    SDL_free(content);
    return ok;
}

static bool unpack_iso(work_t *work, const char *path)
{
    char *folder = SDL_strdup(path);
    folder[files_name(path) - path] = 0;
    char *exe = files_path("%s" SOURCE_EXE, folder);
    bool ok = unpack_image(work, path) && place_exe(work, files_exist(exe) ? exe : NULL);
    SDL_free(exe);
    SDL_free(folder);
    return ok;
}

static bool put_in_place(work_t *work, const known_t *known)
{
    char *place = files_path("%s/%s", work->job->orig, known->game), *old = files_path("%s/old", work->temporary);
    bool there = files_exist(place), ok = !there || SDL_RenamePath(place, old);
    if (ok && !SDL_RenamePath(work->target, place)) {
        ok = false;
        if (there)
            SDL_RenamePath(old, place);
    }
    SDL_free(place);
    SDL_free(old);
    return ok || known_problem(work->problem, "broken", "%s cannot be put in place: %s", known->game, SDL_GetError());
}

static bool has_ending(const char *path, const char *ending)
{
    size_t length = strlen(path), end = strlen(ending);
    return length > end && !SDL_strcasecmp(path + length - end, ending);
}

bool source_unpack(const source_t *job, known_t *known, problem_t *problem)
{
    SDL_Time now = 0;
    work_t work = {.job = job, .problem = problem};
    char *source = SDL_strdup(job->source);
    for (size_t length = strlen(source); length > 3 && (source[length - 1] == '/' || source[length - 1] == '\\');)
        source[--length] = 0;
    if (!files_exist(source))
        return known_problem(problem, "nothing", "%s does not exist", source);
    if (!SDL_CreateDirectory(job->orig))
        return known_problem(problem, "broken", "%s cannot be made: %s", job->orig, SDL_GetError());
    if (files_free_space(job->orig) < SPACE)
        return known_problem(problem, "space", "less than 2 GB are free");
    SDL_GetCurrentTime(&now);
    work.temporary = files_path("%s/.unpack-%llx-%x", job->orig, (unsigned long long)now, (unsigned)SDL_GetPerformanceCounter());
    work.target = files_path("%s/game", work.temporary);
    work.installer = files_path("%s/installer", work.temporary);
    bool ok = (SDL_CreateDirectory(work.target) && SDL_CreateDirectory(work.installer)) || known_problem(problem, "broken", "%s", SDL_GetError());
    if (ok && files_is_folder(source))
        ok = unpack_folder(&work, source);
    else if (ok && has_ending(source, ".zip"))
        ok = unpack_zip(&work, source);
    else if (ok && has_ending(source, ".iso"))
        ok = unpack_iso(&work, source);
    else if (ok)
        ok = known_problem(problem, "nothing", "expected a ZIP, an ISO, a CD drive or a folder");
    ok = ok && known_game(job->config, work.target, known, problem) && put_in_place(&work, known);
    files_remove_tree(work.temporary);
    SDL_free(work.temporary);
    SDL_free(work.target);
    SDL_free(work.installer);
    SDL_free(source);
    if (ok)
        step(&work, 1.0f);
    return ok;
}
