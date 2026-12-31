#include "reshade_setup.h"

#include <SDL3/SDL.h>
#include <string.h>

#include "downloads.h"
#include "games.h"
#include "log.h"
#include "reshade.h"

typedef struct {
    const char *name, *text;
} text_file_t;

static const download_t program = {"https://reshade.me/downloads/ReShade_Setup_6.9.1.exe", "383354d97bab8378bcc132e2e214010f7220f45021903108754bc4dac01b8eca", 0};
static const download_t shaders[] = {
    {"https://github.com/crosire/reshade-shaders/archive/fd0022170615ce0d8162d219bff07232fa6dd84f.zip",
     "a3b110ba5118f3b944d74f0b0746c21280071d389ed98d615bf3c4b3a1778586", 0},
    {"https://github.com/CeeJayDK/SweetFX/archive/93ddf39b357f5da534ed6d34ba4ec8cc7dcfa361.zip",
     "e1e1d6515d29c65fcf115c9692a1c5f91ffb8d9734e6871bcf67ac48588dbbce", 0},
};

static const text_file_t settings_files[] = {
    {"ReShade.ini", "[GENERAL]\nEffectSearchPaths=.\\Shaders\\**\nTextureSearchPaths=.\\Textures\\**\nPresetPath=.\\Presets\\1 Clear.ini\n\n"
                    "[INPUT]\nKeyOverlay=36,0,0,0\nKeyNextPreset=120,0,0,0\nKeyEffects=121,0,0,0\n\n[OVERLAY]\nTutorialProgress=4\n"},
    {"Presets/1 Clear.ini", "Techniques=ContrastAdaptiveSharpen@CAS.fx,Vibrance@Vibrance.fx\nTechniqueSorting=ContrastAdaptiveSharpen@CAS.fx,Vibrance@Vibrance.fx\n\n"
                             "[CAS.fx]\nContrast=0.000000\nSharpening=0.700000\n\n[Vibrance.fx]\nVibrance=0.200000\n"},
    {"Presets/2 Rich.ini", "Techniques=ContrastAdaptiveSharpen@CAS.fx,Vibrance@Vibrance.fx,HDR@FakeHDR.fx\n"
                            "TechniqueSorting=ContrastAdaptiveSharpen@CAS.fx,Vibrance@Vibrance.fx,HDR@FakeHDR.fx\n\n"
                            "[CAS.fx]\nContrast=0.000000\nSharpening=0.700000\n\n[Vibrance.fx]\nVibrance=0.350000\n\n[FakeHDR.fx]\nHDRPower=1.120000\nradius1=0.793000\nradius2=0.870000\n"},
    {"Presets/3 Evening.ini", "Techniques=ContrastAdaptiveSharpen@CAS.fx,LiftGammaGain@LiftGammaGain.fx,Vignette@Vignette.fx\n"
                               "TechniqueSorting=ContrastAdaptiveSharpen@CAS.fx,LiftGammaGain@LiftGammaGain.fx,Vignette@Vignette.fx\n\n"
                               "[CAS.fx]\nContrast=0.000000\nSharpening=0.600000\n\n[LiftGammaGain.fx]\nRGB_Lift=1.010000,1.000000,1.005000\nRGB_Gamma=1.020000,0.990000,0.950000\n"
                               "RGB_Gain=1.080000,1.000000,0.900000\n\n[Vignette.fx]\nAmount=-0.600000\nRadius=2.000000\n"},
};

static SDL_AtomicInt loading, failed;
static transfer_t transfer;
static SDL_Thread *thread;
static char folder[1024];

static void path_of(char *path, size_t size, const char *name)
{
    SDL_snprintf(path, size, "%s/%s", folder, name);
}

static bool keep_library(void *data, const entry_t *entry, const void *bytes)
{
    char path[1400];
    if (strcmp(entry->name, RESHADE_LIBRARY))
        return true;
    path_of(path, sizeof path, RESHADE_LIBRARY);
    return *(bool *)data = download_write(path, bytes, entry->size);
}

static bool keep_shader(void *data, const entry_t *entry, const void *bytes)
{
    char path[1400];
    const char *inside = strchr(entry->name, '/');
    (void)data;
    if (!inside || (strncmp(inside, "/Shaders/", 9) && strncmp(inside, "/Textures/", 10) && strcmp(inside, "/LICENSE")))
        return true;
    path_of(path, sizeof path, strcmp(inside, "/LICENSE") ? inside + 1 : "SweetFX LICENSE");
    return download_write(path, bytes, entry->size);
}

static bool take(const download_t *what, unpack_t keep, void *data)
{
    char path[1400];
    path_of(path, sizeof path, "download.zip");
    bool ok = download(what, path, &transfer) && download_unpack(path, keep, data);
    SDL_RemovePath(path);
    return ok;
}

static bool write_settings(void)
{
    char path[1400];
    for (size_t i = 0; i < SDL_arraysize(settings_files); i++) {
        path_of(path, sizeof path, settings_files[i].name);
        if (!SDL_GetPathInfo(path, NULL) && !download_write(path, settings_files[i].text, strlen(settings_files[i].text)))
            return false;
    }
    return true;
}

static int SDLCALL work(void *unused)
{
    (void)unused;
    bool ok = SDL_CreateDirectory(folder), library = false;
    for (size_t i = 0; ok && i < SDL_arraysize(shaders); i++)
        ok = take(&shaders[i], keep_shader, NULL);
    ok = ok && write_settings() && take(&program, keep_library, &library) && library;
    log_line("ReShade: %s", ok ? "ready" : "failed");
    SDL_SetAtomicInt(&failed, !ok);
    SDL_SetAtomicInt(&loading, 0);
    return 0;
}

static void find_folder(void)
{
    SDL_snprintf(folder, sizeof folder, "%s/" RESHADE_FOLDER, games_settings_folder());
}

reshade_state_t reshade_setup_state(void)
{
    char path[1400];
    if (SDL_GetAtomicInt(&loading))
        return RESHADE_LOADING;
    find_folder();
    path_of(path, sizeof path, RESHADE_LIBRARY);
    return SDL_GetPathInfo(path, NULL) ? RESHADE_THERE : SDL_GetAtomicInt(&failed) ? RESHADE_FAILED : RESHADE_MISSING;
}

void reshade_setup_start(void)
{
    if (SDL_GetAtomicInt(&loading))
        return;
    SDL_WaitThread(thread, NULL);
    find_folder();
    SDL_SetAtomicInt(&transfer.stop, 0);
    SDL_SetAtomicInt(&loading, 1);
    thread = SDL_CreateThread(work, "reshade", NULL);
}

void reshade_setup_close(void)
{
    SDL_SetAtomicInt(&transfer.stop, 1);
    SDL_WaitThread(thread, NULL);
    thread = NULL;
}

static bool ends_with(const char *file, const char *ending)
{
    const char *own = strrchr(file, '.');
    return own && !SDL_strcasecmp(own, ending);
}

bool reshade_setup_knows(const char *file, const void *bytes, size_t size)
{
    static const char mark[] = "Techniques=";
    if (!ends_with(file, ".ini"))
        return ends_with(file, ".fx") || ends_with(file, ".fxh");
    for (size_t i = 0; i + sizeof mark - 1 <= size; i++)
        if (!memcmp((const char *)bytes + i, mark, sizeof mark - 1))
            return true;
    return false;
}

bool reshade_setup_add(const char *file, const void *bytes, size_t size)
{
    char path[1400], name[300];
    find_folder();
    SDL_snprintf(name, sizeof name, "%s/%s", ends_with(file, ".ini") ? "Presets" : "Shaders", file);
    path_of(path, sizeof path, name);
    bool ok = download_write(path, bytes, size);
    log_line("ReShade: %s %s", name, ok ? "added" : "not written");
    return ok;
}

typedef struct {
    char (*names)[RESHADE_LOOK];
    int count;
} looks_t;

static SDL_EnumerationResult SDLCALL take_look(void *data, const char *inside, const char *name)
{
    looks_t *looks = data;
    (void)inside;
    if (ends_with(name, ".ini") && strlen(name) < RESHADE_LOOK && looks->count < RESHADE_LOOKS)
        SDL_strlcpy(looks->names[looks->count++], name, RESHADE_LOOK);
    return SDL_ENUM_CONTINUE;
}

static int SDLCALL by_look(const void *a, const void *b)
{
    return SDL_strcasecmp(a, b);
}

static char *read_choice(char *look, size_t size, char **start, char **end)
{
    static const char mark[] = "PresetPath=";
    char path[1400];
    find_folder();
    path_of(path, sizeof path, "ReShade.ini");
    char *text = SDL_LoadFile(path, NULL), *line = text;
    *look = 0;
    while (line && strncmp(line, mark, sizeof mark - 1)) {
        line = strchr(line, '\n');
        line = line ? line + 1 : NULL;
    }
    if (!line)
        return text;
    *start = line + sizeof mark - 1;
    *end = *start + strcspn(*start, "\r\n");
    const char *name = *end;
    while (name > *start && name[-1] != '\\' && name[-1] != '/')
        name--;
    SDL_strlcpy(look, name, SDL_min(size, (size_t)(*end - name) + 1));
    return text;
}

int reshade_setup_looks(char names[RESHADE_LOOKS][RESHADE_LOOK], int *chosen)
{
    char path[1400], look[RESHADE_LOOK], *start, *end;
    looks_t looks = {names, 0};
    SDL_free(read_choice(look, sizeof look, &start, &end));
    path_of(path, sizeof path, "Presets");
    SDL_EnumerateDirectory(path, take_look, &looks);
    SDL_qsort(names, (size_t)looks.count, RESHADE_LOOK, by_look);
    *chosen = -1;
    for (int i = 0; i < looks.count; i++)
        if (!SDL_strcasecmp(names[i], look))
            *chosen = i;
    return looks.count;
}

bool reshade_setup_choose(const char *name)
{
    char path[1400], look[RESHADE_LOOK], *start = NULL, *end = NULL;
    char *text = read_choice(look, sizeof look, &start, &end);
    path_of(path, sizeof path, "ReShade.ini");
    SDL_IOStream *file = start ? SDL_IOFromFile(path, "wb") : NULL;
    bool ok = file && SDL_WriteIO(file, text, (size_t)(start - text)) == (size_t)(start - text) && SDL_IOprintf(file, ".\\Presets\\%s%s", name, end) > 0;
    if (file)
        ok = SDL_CloseIO(file) && ok;
    SDL_free(text);
    log_line("ReShade: look %s %s", name, ok ? "chosen" : "not chosen");
    return ok;
}
