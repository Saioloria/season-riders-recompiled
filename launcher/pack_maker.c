#include "pack_maker.h"

#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "downloads.h"
#include "enlarge.h"
#include "games.h"
#include "log.h"
#include "packs.h"
#include "texture_file.h"
#include "textures.h"

#define FOLDER "Upscaler"
#define PROGRAM "realesrgan-ncnn-vulkan.exe"
#define BATCH 64
#define TEST_WIDTH 128
#define FARTHEST 24.0
#define SMALL_TILE 64
#define PATIENCE 300000
#define LOOK 250
#define SPACE (3ull << 30)
#define MEGABYTE (1 << 20)

typedef struct {
    char name[96];
    int width, height;
    bool see_through;
    Uint8 *pixels;
} job_t;

typedef struct {
    job_t jobs[BATCH];
    int count;
    bool ok;
} batch_t;

#define KIM "https://huggingface.co/Kim2091/UltraSharp/resolve/920fe218c211f831b43cb30327f203e2b59f5dab/NCNN/4x-UltraSharp-fp16"
#define UPSCAYL "https://raw.githubusercontent.com/upscayl/upscayl/a00d55fee90e0f9435d5eaa86e76700df8199af8/resources/models/remacri-4x"
#define CUSTOM "https://raw.githubusercontent.com/upscayl/custom-models/4b6d2cfa59c7442af115dfc6e50fd8d7d40b96ef/models/4xNomos8kSC"

const maker_model_t maker_models[MAKER_MODELS] = {
    {"UltraSharp", "Kim2091", "CC BY-NC-SA 4.0", false},
    {"Remacri", "FoolhardyVEVO", "CC BY-NC-SA 4.0", false},
    {"Nomos8kSC", "Philip Hofmann", "CC BY 4.0", true},
    {"Real-ESRGAN", "Xintao Wang", "BSD-3-Clause", true},
};

static const char *const file_names[MAKER_MODELS] = {"UltraSharp", "Remacri", "Nomos8kSC", "realesrgan-x4plus"};
static const char *const endings[2] = {".param", ".bin"};
static const download_t upscaler = {"https://github.com/xinntao/Real-ESRGAN/releases/download/v0.2.5.0/realesrgan-ncnn-vulkan-20220424-windows.zip",
                                    "abc02804e17982a3be33675e4d471e91ea374e65b70167abc09e31acb412802d", 45474481};
static const download_t model_files[MAKER_MODELS][2] = {
    {{KIM ".param", "0332002123306541c803cd675280eee7f9cdd96f0804a47129f86ebbf9ed4174", 165579},
     {KIM ".bin", "713ce69a8642b1907cc24da7573560dcc933faf0c74e48ab0b3b379245618701", 33424520}},
    {{UPSCAYL ".param", "859ecba5b3592ecf3e76c93bed65e9f627b5236dd696aae5a84ecf8c93ab65ce", 140295},
     {UPSCAYL ".bin", "a43be595c0d743314c30b50fe7ef188be0c61cc55c46ce81adb79ba4b3c3fb7a", 33424520}},
    {{CUSTOM ".param", "4576ed5c2fc5fa250d3c3d585ef02248f26abdfc1867088078f501fe71e5d61e", 108039},
     {CUSTOM ".bin", "da16e3880d87b177b7c6b659bbd880f8a101b868eb9ebc08d69eaa6d3edc4517", 33424520}},
};
static const char *const wanted_files[] = {PROGRAM, "vcomp140.dll", "models/realesrgan-x4plus.param", "models/realesrgan-x4plus.bin"};

static SDL_AtomicInt state, problem, done, all, seconds;
static transfer_t transfer;
static SDL_Thread *thread;
static int model, tile;
static char game[512], pack[700];
static batch_t batch;
static Uint64 began;

static bool stopped(void)
{
    return SDL_GetAtomicInt(&transfer.stop) != 0;
}

static bool fail(maker_problem_t what)
{
    if (!stopped()) {
        SDL_SetAtomicInt(&problem, what);
        log_line("texture pack: problem %d, %s", what, SDL_GetError());
    }
    return false;
}

static void tool_path(char *path, size_t size, const char *name)
{
    SDL_snprintf(path, size, "%s\\" FOLDER "\\%s", games_settings_folder(), name);
    for (char *c = path; *c; c++)
        if (*c == '/')
            *c = '\\';
}

static void model_path(char *path, size_t size, int which, int part)
{
    char name[96];
    SDL_snprintf(name, sizeof name, "models/%s%s", file_names[which], endings[part]);
    tool_path(path, size, name);
}

static bool has_upscaler(void)
{
    char path[1024];
    for (size_t i = 0; i < SDL_arraysize(wanted_files); i++) {
        tool_path(path, sizeof path, wanted_files[i]);
        if (!SDL_GetPathInfo(path, NULL))
            return false;
    }
    return true;
}

static int bytes_missing(int which)
{
    char path[1024];
    int bytes = has_upscaler() ? 0 : upscaler.size;
    for (int part = 0; part < 2 && model_files[which][part].url; part++) {
        model_path(path, sizeof path, which, part);
        if (!download_is_there(&model_files[which][part], path))
            bytes += model_files[which][part].size;
    }
    return bytes;
}

int maker_megabytes_missing(int which)
{
    return (bytes_missing(which) + MEGABYTE - 1) / MEGABYTE;
}

static bool keep_file(void *data, const entry_t *entry, const void *bytes)
{
    char path[1024];
    (void)data;
    for (size_t i = 0; i < SDL_arraysize(wanted_files); i++)
        if (!strcmp(entry->name, wanted_files[i])) {
            tool_path(path, sizeof path, entry->name);
            return download_write(path, bytes, entry->size);
        }
    return true;
}

static bool fetch(void)
{
    char path[1024];
    SDL_SetAtomicInt(&transfer.bytes, 0);
    SDL_SetAtomicInt(&all, maker_megabytes_missing(model));
    tool_path(path, sizeof path, "models");
    if (!SDL_CreateDirectory(path))
        return fail(MAKER_NOT_WRITTEN);
    if (!has_upscaler()) {
        tool_path(path, sizeof path, "upscaler.zip");
        if (!download(&upscaler, path, &transfer))
            return fail(MAKER_NO_NET);
        bool ok = download_unpack(path, keep_file, NULL) && has_upscaler();
        SDL_RemovePath(path);
        if (!ok)
            return fail(MAKER_NOT_WRITTEN);
    }
    for (int part = 0; part < 2 && model_files[model][part].url; part++) {
        model_path(path, sizeof path, model, part);
        if (!download_is_there(&model_files[model][part], path) && !download(&model_files[model][part], path, &transfer))
            return fail(MAKER_NO_NET);
    }
    return true;
}

static void work_path(char *path, size_t size, const char *side, int number)
{
    char name[64];
    if (number < 0)
        SDL_snprintf(name, sizeof name, "work/%s", side);
    else
        SDL_snprintf(name, sizeof name, "work/%s/%d.png", side, number);
    tool_path(path, size, name);
}

static bool empty_work(void)
{
    char path[1024];
    for (int side = 0; side < 2; side++) {
        for (int i = 0; i < BATCH; i++) {
            work_path(path, sizeof path, side ? "out" : "in", i);
            SDL_RemovePath(path);
        }
        work_path(path, sizeof path, side ? "out" : "in", -1);
        if (!SDL_CreateDirectory(path))
            return fail(MAKER_NOT_WRITTEN);
    }
    return true;
}

static void step_back(SDL_Process *process)
{
    DWORD number = (DWORD)SDL_GetNumberProperty(SDL_GetProcessProperties(process), SDL_PROP_PROCESS_PID_NUMBER, 0);
    HANDLE handle = OpenProcess(PROCESS_SET_INFORMATION, FALSE, number);
    if (handle) {
        SetPriorityClass(handle, IDLE_PRIORITY_CLASS);
        CloseHandle(handle);
    }
}

static SDL_Process *start_upscaler(void)
{
    char exe[1024], in[1024], out[1024], models[1024], size[16];
    tool_path(exe, sizeof exe, PROGRAM);
    tool_path(models, sizeof models, "models");
    work_path(in, sizeof in, "in", -1);
    work_path(out, sizeof out, "out", -1);
    SDL_snprintf(size, sizeof size, "%d", tile);
    const char *arguments[] = {exe, "-i", in, "-o", out, "-m", models, "-n", file_names[model], "-s", "4", "-t", size, "-j", "1:1:1", "-f", "png", NULL};
    SDL_PropertiesID options = SDL_CreateProperties();
    SDL_SetPointerProperty(options, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)arguments);
    SDL_SetBooleanProperty(options, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, true);
    SDL_Process *process = SDL_CreateProcessWithProperties(options);
    SDL_DestroyProperties(options);
    if (process)
        step_back(process);
    else
        log_line("texture pack: the upscaler does not start: %s", SDL_GetError());
    return process;
}

static SDL_Surface *finished_picture(int number)
{
    char path[1024];
    work_path(path, sizeof path, "out", number);
    HANDLE alone = CreateFileA(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (alone == INVALID_HANDLE_VALUE)
        return NULL;
    CloseHandle(alone);
    return SDL_LoadPNG(path);
}

static bool save_job(const job_t *job, const SDL_Surface *large)
{
    char path[1024], part[1100];
    int width, height;
    size_t size = 0;
    Uint8 *pixels = enlarge_finish(large, job->pixels, job->width, job->height, job->see_through, &width, &height);
    Uint8 *file = pixels ? texture_file_make(pixels, (Uint32)width, (Uint32)height, job->see_through, &size) : NULL;
    free(pixels);
    SDL_snprintf(path, sizeof path, "%s\\%s.dds", pack, job->name);
    SDL_snprintf(part, sizeof part, "%s.part", path);
    bool ok = file && SDL_SaveFile(part, file, size) && SDL_RenamePath(part, path);
    free(file);
    return ok;
}

static void guess_time(void)
{
    int ready = SDL_GetAtomicInt(&done), whole = SDL_GetAtomicInt(&all);
    if (ready)
        SDL_SetAtomicInt(&seconds, (int)((SDL_GetTicks() - began) / 1000 * (Uint64)(whole - ready) / (Uint64)ready));
}

static bool take_finished(bool taken[BATCH], int *missing)
{
    *missing = 0;
    for (int i = 0; i < batch.count; i++) {
        SDL_Surface *large = taken[i] ? NULL : finished_picture(i);
        if (!taken[i] && !large)
            ++*missing;
        if (!large)
            continue;
        bool ok = save_job(&batch.jobs[i], large);
        SDL_DestroySurface(large);
        if (!ok)
            return fail(MAKER_NOT_WRITTEN);
        taken[i] = true;
        SDL_AddAtomicInt(&done, 1);
        guess_time();
    }
    return true;
}

static bool run_batch(void)
{
    bool taken[BATCH] = {false}, ended = false, ok = true;
    int missing = batch.count, before = missing;
    Uint64 last = SDL_GetTicks();
    SDL_Process *process = start_upscaler();
    if (!process)
        return fail(MAKER_NO_CARD);
    while (ok && missing && !stopped() && SDL_GetTicks() - last < PATIENCE) {
        bool was_ended = ended;
        ended = ended || SDL_WaitProcess(process, false, NULL);
        ok = take_finished(taken, &missing);
        if (missing != before)
            last = SDL_GetTicks();
        else if (was_ended)
            break;
        before = missing;
        SDL_Delay(LOOK);
    }
    if (!ended)
        SDL_KillProcess(process, true);
    SDL_WaitProcess(process, true, NULL);
    SDL_DestroyProcess(process);
    return ok && !stopped() && (!missing || fail(MAKER_BROKE_OFF));
}

static void forget_batch(void)
{
    for (int i = 0; i < batch.count; i++)
        free(batch.jobs[i].pixels);
    batch.count = 0;
}

static bool finish_batch(void)
{
    batch.ok = !batch.count || run_batch();
    forget_batch();
    return batch.ok && empty_work();
}

static bool is_made(const char *name)
{
    char path[1024];
    SDL_snprintf(path, sizeof path, "%s\\%s.dds", pack, name);
    return SDL_GetPathInfo(path, NULL);
}

static bool count_texture(void *data, const game_texture_t *texture)
{
    (void)data;
    if (!is_made(texture->name))
        SDL_AddAtomicInt(&all, 1);
    return !stopped();
}

static bool add_picture(const char *name, const Uint8 *pixels, int width, int height, bool see_through)
{
    char path[1024];
    job_t *job = &batch.jobs[batch.count];
    SDL_Surface *picture = enlarge_prepare(pixels, width, height, see_through);
    work_path(path, sizeof path, "in", batch.count);
    bool ok = picture && SDL_SavePNG(picture, path);
    SDL_DestroySurface(picture);
    *job = (job_t){.width = width, .height = height, .see_through = see_through, .pixels = malloc((size_t)width * height * 4)};
    SDL_strlcpy(job->name, name, sizeof job->name);
    if (job->pixels)
        memcpy(job->pixels, pixels, (size_t)width * height * 4);
    batch.count++;
    return (ok && job->pixels) || fail(MAKER_NOT_WRITTEN);
}

static bool make_texture(void *data, const game_texture_t *texture)
{
    (void)data;
    if (is_made(texture->name))
        return !stopped();
    batch.ok = add_picture(texture->name, texture->pixels, (int)texture->width, (int)texture->height, texture->see_through);
    return batch.ok && (batch.count < BATCH || finish_batch()) && !stopped();
}

static bool enough_space(void)
{
    ULARGE_INTEGER left;
    return !GetDiskFreeSpaceExA(game, &left, NULL, NULL) || left.QuadPart > SPACE;
}

static double test_difference(const Uint8 *pixels, const SDL_Surface *large)
{
    int width, height;
    double sum = 0.0;
    Uint8 *made = enlarge_finish(large, pixels, TEST_WIDTH, TEST_WIDTH, false, &width, &height);
    if (!made)
        return 255.0;
    for (int y = 0; y < TEST_WIDTH; y++)
        for (int x = 0; x < TEST_WIDTH; x++)
            for (int c = 0; c < 3; c++) {
                int mean = 0;
                for (int i = 0; i < ENLARGED * ENLARGED; i++)
                    mean += made[((size_t)(y * ENLARGED + i / ENLARGED) * width + x * ENLARGED + i % ENLARGED) * 4 + c];
                sum += abs(mean / (ENLARGED * ENLARGED) - pixels[(y * TEST_WIDTH + x) * 4 + c]);
            }
    free(made);
    return sum / (TEST_WIDTH * TEST_WIDTH * 3);
}

static bool test_once(double *difference)
{
    static Uint8 pixels[TEST_WIDTH * TEST_WIDTH * 4];
    bool ended = false;
    SDL_Surface *large = NULL;
    for (int i = 0; i < TEST_WIDTH * TEST_WIDTH; i++) {
        int x = i % TEST_WIDTH, y = i / TEST_WIDTH;
        const Uint8 color[4] = {(Uint8)(x * 2), (Uint8)(y * 2), (Uint8)((x / 16 + y / 16) % 2 * 160 + 40), 255};
        memcpy(pixels + i * 4, color, 4);
    }
    if (!empty_work() || !add_picture("test", pixels, TEST_WIDTH, TEST_WIDTH, false))
        return false;
    SDL_Process *process = start_upscaler();
    Uint64 start = SDL_GetTicks();
    while (process && !large && !stopped() && SDL_GetTicks() - start < PATIENCE) {
        bool last = ended;
        ended = ended || SDL_WaitProcess(process, false, NULL);
        large = finished_picture(0);
        if (last && !large)
            break;
        SDL_Delay(LOOK);
    }
    if (process && !ended)
        SDL_KillProcess(process, true);
    if (process)
        SDL_WaitProcess(process, true, NULL);
    SDL_DestroyProcess(process);
    forget_batch();
    *difference = large ? test_difference(pixels, large) : -1.0;
    SDL_DestroySurface(large);
    log_line("texture pack: test with %s, tiles %d, difference %.1f, %u ms", maker_models[model].name, tile, *difference, (unsigned)(SDL_GetTicks() - start));
    return empty_work() && *difference >= 0.0 && *difference < FARTHEST;
}

static bool test(void)
{
    static const int tiles[] = {0, SMALL_TILE};
    double difference = -1.0;
    for (size_t i = 0; i < SDL_arraysize(tiles) && !stopped(); i++) {
        tile = tiles[i];
        if (test_once(&difference))
            return true;
    }
    return fail(difference < 0.0 ? MAKER_NO_CARD : MAKER_WRONG_PICTURE);
}

static int SDLCALL prepare(void *unused)
{
    (void)unused;
    SDL_SetAtomicInt(&state, MAKER_LOADING);
    bool ok = fetch();
    if (ok) {
        SDL_SetAtomicInt(&state, MAKER_TESTING);
        ok = test();
    }
    SDL_SetAtomicInt(&done, 0);
    SDL_SetAtomicInt(&all, 0);
    if (ok && (textures_each(game, true, count_texture, NULL) < 0))
        ok = fail(MAKER_NO_TEXTURES);
    SDL_SetAtomicInt(&state, stopped() ? MAKER_STOPPED : !ok ? MAKER_FAILED : SDL_GetAtomicInt(&all) ? MAKER_READY : MAKER_DONE);
    return 0;
}

static int SDLCALL work(void *unused)
{
    (void)unused;
    SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_LOW);
    batch.ok = true;
    began = SDL_GetTicks();
    bool ok = SDL_CreateDirectory(pack) || fail(MAKER_NOT_WRITTEN);
    ok = ok && (enough_space() || fail(MAKER_NO_SPACE)) && empty_work();
    ok = ok && (textures_each(game, true, make_texture, NULL) >= 0 || fail(MAKER_NO_TEXTURES));
    ok = ok && batch.ok && !stopped() && finish_batch();
    forget_batch();
    log_line("texture pack: %s, %d of %d textures in %u s", maker_models[model].name, SDL_GetAtomicInt(&done), SDL_GetAtomicInt(&all),
             (unsigned)((SDL_GetTicks() - began) / 1000));
    SDL_SetAtomicInt(&state, stopped() ? MAKER_STOPPED : ok ? MAKER_DONE : MAKER_FAILED);
    return 0;
}

static void run(SDL_ThreadFunction function, maker_state_t first)
{
    SDL_WaitThread(thread, NULL);
    SDL_SetAtomicInt(&transfer.stop, 0);
    SDL_SetAtomicInt(&state, first);
    thread = SDL_CreateThread(function, "texture pack", NULL);
}

void maker_test(int which, const char *game_folder)
{
    if (maker_is_busy())
        return;
    model = which;
    SDL_strlcpy(game, game_folder, sizeof game);
    SDL_snprintf(pack, sizeof pack, "%s\\" TEXTURE_PACKS "\\%s", game, maker_models[which].name);
    run(prepare, MAKER_LOADING);
}

void maker_start(void)
{
    if (maker_state(NULL) == MAKER_READY)
        run(work, MAKER_WORKING);
}

void maker_stop(void)
{
    SDL_SetAtomicInt(&transfer.stop, 1);
}

void maker_forget(void)
{
    if (!maker_is_busy())
        SDL_SetAtomicInt(&state, MAKER_IDLE);
}

maker_state_t maker_state(maker_report_t *report)
{
    maker_state_t now = (maker_state_t)SDL_GetAtomicInt(&state);
    if (report)
        *report = (maker_report_t){(maker_problem_t)SDL_GetAtomicInt(&problem), now == MAKER_LOADING ? SDL_GetAtomicInt(&transfer.bytes) / MEGABYTE : SDL_GetAtomicInt(&done),
                                   SDL_GetAtomicInt(&all), SDL_GetAtomicInt(&seconds)};
    return now;
}

bool maker_is_busy(void)
{
    maker_state_t now = maker_state(NULL);
    return now == MAKER_LOADING || now == MAKER_TESTING || now == MAKER_WORKING;
}

void maker_close(void)
{
    maker_stop();
    SDL_WaitThread(thread, NULL);
    thread = NULL;
}
