#include "compile.h"

#include <stdlib.h>
#include <string.h>

#include "files.h"

#define TARGET "--target=i686-w64-mingw32"
#define BASE "0x10000000"
#define KEY "code.key"
#define HOST "_season_riders_host"
#define JOBS 32
#define WORDS 40
#define SHOWN 400
#define WAIT 4
#define SYMBOL 18
#define SECTION_UNKNOWN 0
#define GLOBAL 2

typedef struct {
    char **at;
    int count, room;
} names_t;

typedef struct {
    SDL_Process *process;
    char output[SHOWN + 1];
    size_t length;
} running_t;

typedef struct {
    char *path;
    bool all_in_one;
} compiler_t;

typedef struct {
    char *source, *object;
    uint64_t size;
} unit_t;

static const char *const flags[] = {TARGET, "-O2", "-fwrapv", "-fno-strict-aliasing", "-msse2", "-mfpmath=sse", "-fno-ident", "-w", "-DRECOMP_FIXED_HOST", "-DRECOMP_X87_PC",
                                    "-DRECOMP_FLAT_MEMORY", "-DRECOMP_LOCAL_REGS", "-DRECOMP_X87_RING", "-DRECOMP_X87_LOCAL", "-DRECOMP_RESOLVE_CACHE=16384"};
static const char *const pointers[][2] = {{"__imp___setjmp3", "_code_setjmp"}, {"__imp____acrt_iob_func", "_code_streams"}};

static int SDLCALL compare_names(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

static void names_add(names_t *names, const char *name, size_t length)
{
    if (names->count == names->room) {
        names->room = names->room ? names->room * 2 : 256;
        names->at = SDL_realloc(names->at, (size_t)names->room * sizeof *names->at);
        if (!names->at)
            abort();
    }
    names->at[names->count++] = SDL_strndup(name, length);
}

static void names_sort(names_t *names)
{
    int kept = 0;
    if (names->count)
        SDL_qsort(names->at, (size_t)names->count, sizeof *names->at, compare_names);
    for (int i = 0; i < names->count; i++) {
        if (kept && !strcmp(names->at[kept - 1], names->at[i]))
            SDL_free(names->at[i]);
        else
            names->at[kept++] = names->at[i];
    }
    names->count = kept;
}

static bool names_have(const names_t *names, const char *name)
{
    return names->count && SDL_bsearch(&name, names->at, (size_t)names->count, sizeof *names->at, compare_names);
}

static void names_free(names_t *names)
{
    for (int i = 0; i < names->count; i++)
        SDL_free(names->at[i]);
    SDL_free(names->at);
}

uint32_t compile_stamp(const char *host)
{
    uint8_t start[4096];
    SDL_IOStream *file = SDL_IOFromFile(host, "rb");
    size_t size = file ? SDL_ReadIO(file, start, sizeof start) : 0;
    SDL_CloseIO(file);
    uint32_t at = size > 64 ? files_number(start + 60, 4) : 0;
    return at && at + 12 <= size ? files_number(start + at + 8, 4) : 0;
}

bool compile_is_current(const char *folder, const char *host)
{
    char *key = files_path("%s/" KEY, folder), *code = files_path("%s/code.dll", folder), *text = files_read(key, NULL);
    unsigned made_for = 0;
    bool current = text && SDL_sscanf(text, "%x", &made_for) == 1 && made_for && made_for == compile_stamp(host) && files_exist(code);
    SDL_free(text);
    SDL_free(key);
    SDL_free(code);
    return current;
}

static compiler_t find_compiler(const char *folder)
{
    static const char *const names[] = {"llvm.exe", "llvm", "clang.exe", "clang"};
    for (size_t i = 0; i < SDL_arraysize(names); i++) {
        char *path = files_program(files_path("%s/bin/%s", folder, names[i]));
        if (files_exist(path))
            return (compiler_t){path, i < 2};
        SDL_free(path);
    }
    return (compiler_t){files_program(files_path("%s/bin/clang.exe", folder)), false};
}

static bool start(running_t *running, const compiler_t *compiler, const char *tool, const char *const *options, problem_t *problem)
{
    const char *arguments[WORDS] = {compiler->path, tool};
    char *other = NULL;
    int count = 2;
    if (!compiler->all_in_one) {
        count = 1;
        if (SDL_strcmp(tool, "clang")) {
            const char *name = files_name(compiler->path), *ending = SDL_strrchr(name, '.');
            other = files_path("%.*s%s%s", (int)(name - compiler->path), compiler->path, tool, ending ? ending : "");
            arguments[0] = other;
        }
    }
    while (*options && count < WORDS - 1)
        arguments[count++] = *options++;
    arguments[count] = NULL;
    SDL_PropertiesID wanted = SDL_CreateProperties();
    SDL_SetPointerProperty(wanted, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)arguments);
    SDL_SetNumberProperty(wanted, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_NULL);
    SDL_SetNumberProperty(wanted, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
    SDL_SetBooleanProperty(wanted, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
    running->process = SDL_CreateProcessWithProperties(wanted);
    running->length = 0;
    SDL_DestroyProperties(wanted);
    SDL_free(other);
    return running->process || known_problem(problem, "build", "%s does not start: %s", tool, SDL_GetError());
}

static void listen(running_t *running)
{
    char part[512];
    SDL_IOStream *output = SDL_GetProcessOutput(running->process);
    for (size_t size; (size = SDL_ReadIO(output, part, sizeof part)) > 0;) {
        size_t kept = SDL_min(size, SHOWN - running->length);
        memcpy(running->output + running->length, part, kept);
        running->length += kept;
    }
    running->output[running->length] = 0;
}

static bool ended(running_t *running, bool *ok, problem_t *problem)
{
    int code = 0;
    listen(running);
    if (!SDL_WaitProcess(running->process, false, &code))
        return false;
    listen(running);
    SDL_DestroyProcess(running->process);
    running->process = NULL;
    if (code) {
        for (char *at = running->output; *at; at++)
            if (*at == '\n' || *at == '\r')
                *at = ' ';
        known_problem(problem, "build", "%s", running->output[0] ? running->output : "the compiler stopped without a word");
        *ok = false;
    }
    return true;
}

static bool run(const compiler_t *compiler, const char *tool, const char *const *options, problem_t *problem)
{
    running_t running = {0};
    bool ok = start(&running, compiler, tool, options, problem);
    while (ok && !ended(&running, &ok, problem))
        SDL_Delay(WAIT);
    return ok;
}

static int SDLCALL largest_first(const void *a, const void *b)
{
    uint64_t first = ((const unit_t *)a)->size, second = ((const unit_t *)b)->size;
    return first < second ? 1 : first > second ? -1 : 0;
}

static unit_t *list_units(const compile_t *job, int *count)
{
    char *folder = files_path("%s/src", job->folder), **names = SDL_GlobDirectory(folder, "*.c", 0, count);
    unit_t *units = SDL_calloc((size_t)*count + 1, sizeof *units);
    int kept = 0;
    for (int i = 0; names && i < *count; i++) {
        if (!SDL_strcmp(names[i], "recomp_part.c"))
            continue;
        units[kept].source = files_path("%s/%s", folder, names[i]);
        units[kept].object = files_path("%s/objects/%.*s.o", job->folder, (int)strlen(names[i]) - 2, names[i]);
        units[kept].size = files_size(units[kept].source);
        kept++;
    }
    if (kept) {
        units[kept].source = files_path("%s/code_part.c", job->runtime);
        units[kept].object = files_path("%s/objects/code_part.o", job->folder);
        units[kept].size = files_size(units[kept].source);
        kept++;
        SDL_qsort(units, (size_t)kept, sizeof *units, largest_first);
    }
    *count = kept;
    SDL_free(names);
    SDL_free(folder);
    return units;
}

static bool compile_units(const compile_t *job, const compiler_t *compiler, const unit_t *units, int count, problem_t *problem)
{
    running_t running[JOBS] = {0};
    char *headers = files_path("-I%s/runtime/recomp32", job->toolkit), *native = files_path("-I%s/runtime/native32", job->toolkit), *own = files_path("-I%s", job->runtime);
    int jobs = SDL_clamp(job->jobs, 1, JOBS), next = 0, done = 0, busy = 0;
    bool ok = true;
    while (busy || (ok && next < count)) {
        bool idle = true;
        if (ok && known_stopped()) {
            for (int i = 0; i < jobs; i++)
                if (running[i].process)
                    SDL_KillProcess(running[i].process, true);
            ok = false;
        }
        for (int i = 0; i < jobs; i++) {
            if (running[i].process && ended(&running[i], &ok, problem)) {
                busy--;
                idle = false;
                job->progress((float)++done / (float)(count + 1), job->data);
            }
            if (!running[i].process && ok && next < count) {
                const char *arguments[WORDS] = {0};
                int used = 0;
                for (size_t k = 0; k < SDL_arraysize(flags); k++)
                    arguments[used++] = flags[k];
                const char *const more[] = {headers, native, own, "-c", units[next].source, "-o", units[next].object};
                for (size_t k = 0; k < SDL_arraysize(more); k++)
                    arguments[used++] = more[k];
                ok = start(&running[i], compiler, "clang", arguments, problem);
                busy += ok;
                next++;
                idle = false;
            }
        }
        if (idle)
            SDL_Delay(WAIT);
    }
    SDL_free(headers);
    SDL_free(native);
    SDL_free(own);
    return ok;
}

static bool read_symbols(const char *path, names_t *wanted, names_t *own)
{
    size_t size = 0;
    uint8_t *file = (uint8_t *)files_read(path, &size);
    bool ok = file && size >= 20;
    uint64_t table = ok ? files_number(file + 8, 4) : 0, count = ok ? files_number(file + 12, 4) : 0, texts = table + count * SYMBOL;
    ok = ok && texts + 4 <= size;
    for (uint64_t i = 0; ok && i < count; i += 1u + file[table + i * SYMBOL + 17]) {
        const uint8_t *symbol = file + table + i * SYMBOL;
        uint64_t place = texts + files_number(symbol + 4, 4);
        const char *name = files_number(symbol, 4) ? (const char *)symbol : (const char *)file + place;
        size_t length = files_number(symbol, 4) ? SDL_strnlen(name, 8) : place < size ? SDL_strnlen(name, size - (size_t)place) : 0;
        if (symbol[16] != GLOBAL)
            continue;
        bool missing = files_number(symbol + 12, 2) == SECTION_UNKNOWN && !files_number(symbol + 8, 4);
        names_add(missing ? wanted : own, name, length);
    }
    SDL_free(file);
    return ok;
}

static bool read_helpers(const char *path, names_t *inside)
{
    size_t size = 0;
    uint8_t *file = (uint8_t *)files_read(path, &size);
    bool ok = file && size > 72 && !memcmp(file, "!<arch>\n/ ", 10);
    uint32_t count = ok ? SDL_Swap32BE(*(const uint32_t *)(file + 68)) : 0;
    uint64_t at = 72 + (uint64_t)count * 4;
    for (uint32_t i = 0; ok && i < count && at < size; i++) {
        size_t length = SDL_strnlen((const char *)file + at, size - (size_t)at);
        names_add(inside, (const char *)file + at, length);
        at += length + 1;
    }
    SDL_free(file);
    return ok;
}

typedef struct {
    const char *name;
    uint32_t address;
} place_t;

static int SDLCALL compare_places(const void *a, const void *b)
{
    return strcmp(((const place_t *)a)->name, ((const place_t *)b)->name);
}

static place_t *read_map(char *text, int *count)
{
    int room = 4096;
    place_t *places = SDL_malloc((size_t)room * sizeof *places);
    *count = 0;
    for (char *rest = text, *line; (line = SDL_strtok_r(rest, "\r\n", &rest)) != NULL;) {
        char *parts[3], *in = line;
        int found = 0;
        while (found < 3 && (parts[found] = SDL_strtok_r(in, " \t", &in)) != NULL)
            found++;
        if (found < 3 || strlen(parts[0]) != 13 || parts[0][4] != ':' || strlen(parts[2]) != 8)
            continue;
        if (*count == room && (places = SDL_realloc(places, (size_t)(room *= 2) * sizeof *places)) == NULL)
            abort();
        places[(*count)++] = (place_t){parts[1], (uint32_t)SDL_strtoul(parts[2], NULL, 16)};
    }
    SDL_qsort(places, (size_t)*count, sizeof *places, compare_places);
    return places;
}

static char *map_path(const char *host)
{
    size_t length = strlen(host);
    return files_path("%.*s.map", (int)(length > 4 && host[length - 4] == '.' ? length - 4 : length), host);
}

static bool write_symbols(const char *path, const names_t *wanted, const names_t *own, const names_t *inside, const char *host, problem_t *problem)
{
    int count = 0;
    char *map = map_path(host), *text = files_read(map, NULL);
    place_t *places = text ? read_map(text, &count) : NULL;
    SDL_IOStream *out = places ? SDL_IOFromFile(path, "wb") : NULL;
    bool ok = out || known_problem(problem, "build", "%s cannot be read", files_name(map));
    for (int i = 0; ok && i < wanted->count; i++) {
        place_t asked = {wanted->at[i], 0};
        if (names_have(own, asked.name) || names_have(inside, asked.name))
            continue;
        if (!strcmp(asked.name, HOST)) {
            SDL_IOprintf(out, ".globl %s\n.set %s, 0x%x\n", HOST, HOST, (unsigned)compile_stamp(host));
            continue;
        }
        for (size_t k = 0; k < SDL_arraysize(pointers); k++)
            if (!strcmp(asked.name, pointers[k][0]))
                asked.name = pointers[k][1];
        const place_t *found = SDL_bsearch(&asked, places, (size_t)count, sizeof *places, compare_places);
        if (found)
            SDL_IOprintf(out, ".globl %s\n.set %s, 0x%x\n", wanted->at[i], wanted->at[i], (unsigned)found->address);
        else
            ok = known_problem(problem, "build", "%s is not in %s", wanted->at[i], files_name(host));
    }
    ok = SDL_CloseIO(out) && ok;
    SDL_free(places);
    SDL_free(text);
    SDL_free(map);
    return ok;
}

static void write_slashes(SDL_IOStream *out, const char *path)
{
    SDL_IOprintf(out, "\"");
    for (; *path; path++)
        SDL_IOprintf(out, "%c", *path == '\\' ? '/' : *path);
    SDL_IOprintf(out, "\"\n");
}

static bool link_units(const compile_t *job, const compiler_t *compiler, const unit_t *units, int count, problem_t *problem)
{
    names_t wanted = {0}, own = {0}, inside = {0};
    char *helpers = files_path("%s/lib/libclang_rt.builtins-i386.a", job->compiler), *symbols = files_path("%s/objects/host.s", job->folder), *host = files_path("%s/objects/host.o", job->folder);
    char *listing = files_path("%s/objects/link.txt", job->folder), *list = files_path("@%s", listing), *output = files_path("%s/code.dll", job->folder);
    bool ok = read_helpers(helpers, &inside) || known_problem(problem, "build", "%s cannot be read", helpers);
    for (int i = 0; ok && i < count; i++)
        ok = read_symbols(units[i].object, &wanted, &own) || known_problem(problem, "build", "%s cannot be read", units[i].object);
    names_sort(&wanted);
    names_sort(&own);
    names_sort(&inside);
    ok = ok && write_symbols(symbols, &wanted, &own, &inside, job->host, problem);
    const char *const assemble[] = {TARGET, "-c", symbols, "-o", host, NULL};
    ok = ok && run(compiler, "clang", assemble, problem);
    SDL_IOStream *out = ok ? SDL_IOFromFile(listing, "wb") : NULL;
    for (int i = 0; out && i < count; i++)
        write_slashes(out, units[i].object);
    if (out) {
        write_slashes(out, host);
        write_slashes(out, helpers);
    }
    ok = ok && SDL_CloseIO(out);
    const char *const link[] = {"-m", "i386pe", "-shared", "--image-base", BASE, "--disable-dynamicbase", "--entry", "_season_riders_start@12", "-o", output, list, NULL};
    ok = ok && run(compiler, "ld.lld", link, problem);
    names_free(&wanted);
    names_free(&own);
    names_free(&inside);
    char *const paths[] = {helpers, symbols, host, listing, list, output};
    for (size_t i = 0; i < SDL_arraysize(paths); i++)
        SDL_free(paths[i]);
    return ok;
}

bool compile_library(const compile_t *job, problem_t *problem)
{
    char text[16];
    int count = 0;
    compiler_t compiler = find_compiler(job->compiler);
    char *key = files_path("%s/" KEY, job->folder), *objects = files_path("%s/objects", job->folder);
    SDL_RemovePath(key);
    SDL_CreateDirectory(objects);
    unit_t *units = list_units(job, &count);
    bool ok = count || known_problem(problem, "build", "there is no translated code in %s", job->folder);
    ok = ok && compile_units(job, &compiler, units, count, problem) && link_units(job, &compiler, units, count, problem);
    SDL_snprintf(text, sizeof text, "%08x", (unsigned)compile_stamp(job->host));
    ok = ok && (files_write(key, text) || known_problem(problem, "build", "%s", SDL_GetError()));
    if (ok) {
        files_remove_tree(objects);
        job->progress(1.0f, job->data);
    }
    for (int i = 0; i < count; i++) {
        SDL_free(units[i].source);
        SDL_free(units[i].object);
    }
    SDL_free(units);
    SDL_free(compiler.path);
    SDL_free(key);
    SDL_free(objects);
    return ok;
}
