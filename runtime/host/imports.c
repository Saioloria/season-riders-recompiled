#include "imports.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "api.h"
#include "engine.h"
#include "engine_info.h"
#include "film.h"
#include "hud.h"
#include "log.h"
#include "mods.h"
#include "options.h"
#include "paths.h"
#include "saving.h"
#include "shim.h"
#include "texts.h"
#include "unicode.h"

#define NO_FILE 0xFFFFFFFFu
#define LOCAL_FOLDER 0x1C
#define UTF8 65001u

static recomp_func_t usual(const char *name)
{
    static const win32hle_shim *const tables[] = {win32hle_kernel32, win32hle_kernel32_ext, win32hle_kernel32_crt, win32hle_module};
    for (size_t i = 0; i < SDL_arraysize(tables); i++)
        for (const win32hle_shim *shim = tables[i]; shim->name; shim++)
            if (!strcmp(shim->name, name))
                return shim->fn;
    hle_fatal("%s is not there", name);
    return NULL;
}

static void own_CreateFileA(void)
{
    static recomp_func_t open_file;
    char wanted[MAX_PATH], changed[MAX_PATH], guest[MAX_PATH], texts[MAX_PATH];
    bool writes = (A32(1) & GENERIC_WRITE) != 0;
    if (!open_file)
        open_file = usual("CreateFileA");
    paths_to_host(ASTR(0), wanted, sizeof wanted);
    const char *path = wanted;
    if (writes) {
        path = saving_path(path, changed, sizeof changed);
        saving_keep_before(path);
        hle_path_changed();
    } else {
        paths_of_texts(texts, sizeof texts);
        if (texts_make(path, texts)) {
            hle_path_changed();
            path = texts;
        }
    }
    uint32_t mark = hle_scratch_mark();
    if (path != wanted) {
        paths_to_guest(path, guest, sizeof guest);
        MEM32(g_esp + 4) = hle_scratch_copy(guest, (uint32_t)strlen(guest) + 1);
    }
    open_file();
    hle_scratch_release(mark);
    if (!writes && g_eax != NO_FILE) {
        saving_was_read(path);
        mods_open(g_eax, path);
    }
    hud_file(path, writes);
    log_line("file %s %s: %s", writes ? "write" : "read", path, g_eax == NO_FILE ? "failed" : "ok");
}

static void own_ReadFile(void)
{
    static recomp_func_t read_file;
    if (!mods_have(A32(0))) {
        if (!read_file)
            read_file = usual("ReadFile");
        read_file();
        return;
    }
    uint32_t got = mods_read(A32(0), APTR(1), A32(2));
    if (A32(3))
        MEM32(A32(3)) = got;
    g_eax = 1;
    g_esp += 4 + 5 * 4;
}

static void own_SetFilePointer(void)
{
    static recomp_func_t set_pointer;
    if (!mods_have(A32(0))) {
        if (!set_pointer)
            set_pointer = usual("SetFilePointer");
        set_pointer();
        return;
    }
    int64_t place = A32(2) ? (int64_t)((uint64_t)MEM32(A32(2)) << 32 | A32(1)) : (int32_t)A32(1);
    place = mods_seek(A32(0), place, A32(3) == FILE_CURRENT ? SDL_IO_SEEK_CUR : A32(3) == FILE_END ? SDL_IO_SEEK_END : SDL_IO_SEEK_SET);
    if (A32(2) && place >= 0)
        MEM32(A32(2)) = 0;
    g_eax = place < 0 ? NO_FILE : (uint32_t)place;
    g_esp += 4 + 4 * 4;
}

static void own_CloseHandle(void)
{
    static recomp_func_t close_handle;
    if (!close_handle)
        close_handle = usual("CloseHandle");
    if (mods_have(A32(0)))
        mods_close(A32(0));
    close_handle();
}

FUNCTION(GetLogicalDriveStringsA, 2)
{
    char names[PATHS_DRIVES];
    uint32_t length = (uint32_t)paths_drives(names);
    if (A32(0) <= length)
        RETURN(length + 1);
    memcpy(APTR(1), names, length + 1);
    RETURN(length);
}

FUNCTION(GetDriveTypeA, 1)
{
    RETURN(paths_is_disc(A32(0) ? ASTR(0) : "") ? DRIVE_CDROM : DRIVE_FIXED);
}

FUNCTION(SHGetSpecialFolderPathA, 4)
{
    bool known = (A32(2) & 0xFF) == LOCAL_FOLDER;
    strcpy(ASTR(1), known ? PATHS_USER : "");
    log_line("folder %02X: %s", A32(2), known ? options.user : "not known");
    RETURN(known);
}

FUNCTION(GetModuleFileNameA, 3)
{
    int length = snprintf(ASTR(1), A32(2), PATHS_GAME "%s", engine_info.exe_name);
    RETURN(SDL_min((uint32_t)length, A32(2)));
}

FUNCTION(SetUnhandledExceptionFilter, 1)
{
    RETURN(0);
}

FUNCTION(GetACP, 0)
{
    RETURN(engine_text_is_utf8 ? UTF8 : 1252);
}

static void own_MultiByteToWideChar(void)
{
    static recomp_func_t convert;
    if (!convert)
        convert = usual("MultiByteToWideChar");
    if (A32(0) != UTF8) {
        convert();
        return;
    }
    g_eax = unicode_wide(ASTR(2), (int)A32(3), A32(5) ? APTR(4) : NULL, A32(5));
    g_esp += 4 + 6 * 4;
}

static void own_WideCharToMultiByte(void)
{
    static recomp_func_t convert;
    if (!convert)
        convert = usual("WideCharToMultiByte");
    if (A32(0) != UTF8) {
        convert();
        return;
    }
    g_eax = unicode_narrow(APTR(2), (int)A32(3), A32(5) ? APTR(4) : NULL, A32(5));
    g_esp += 4 + 8 * 4;
}

typedef struct {
    uint16_t year, month, weekday, day, hour, minute, second, thousandth;
} moment_t;

static moment_t moment_at(uint32_t place)
{
    SDL_Time ticks;
    SDL_DateTime now = {0};
    if (place)
        return *(const moment_t *)hle_ptr(place);
    SDL_GetCurrentTime(&ticks);
    SDL_TimeToDateTime(ticks, &now, true);
    return (moment_t){(uint16_t)now.year, (uint16_t)now.month, (uint16_t)now.day_of_week, (uint16_t)now.day, (uint16_t)now.hour, (uint16_t)now.minute, (uint16_t)now.second, 0};
}

static uint32_t write_moment(const char *text, uint32_t to, uint32_t room)
{
    uint32_t length = (uint32_t)strlen(text) + 1;
    if (!room)
        return length;
    if (room < length)
        return 0;
    for (uint32_t i = 0; i < length; i++)
        MEM16(to + i * 2) = (uint8_t)text[i];
    return length;
}

FUNCTION(GetDateFormatW, 6)
{
    char text[32];
    moment_t moment = moment_at(A32(2));
    SDL_DateFormat order = SDL_DATE_FORMAT_YYYYMMDD;
    SDL_GetDateTimeLocalePreferences(&order, NULL);
    if (order == SDL_DATE_FORMAT_DDMMYYYY)
        snprintf(text, sizeof text, "%02u.%02u.%04u", moment.day, moment.month, moment.year);
    else if (order == SDL_DATE_FORMAT_MMDDYYYY)
        snprintf(text, sizeof text, "%u/%u/%04u", moment.month, moment.day, moment.year);
    else
        snprintf(text, sizeof text, "%04u-%02u-%02u", moment.year, moment.month, moment.day);
    RETURN(write_moment(text, A32(4), A32(5)));
}

FUNCTION(GetTimeFormatW, 6)
{
    char text[32];
    moment_t moment = moment_at(A32(2));
    if (A32(1) & TIME_NOSECONDS)
        snprintf(text, sizeof text, "%02u:%02u", moment.hour, moment.minute);
    else
        snprintf(text, sizeof text, "%02u:%02u:%02u", moment.hour, moment.minute, moment.second);
    RETURN(write_moment(text, A32(4), A32(5)));
}

FUNCTION(TerminateThread, 2)
{
    log_line("the game wants to stop a thread of its own by force");
    RETURN(0);
}

FUNCTION(ExitProcess, 1)
{
    uint32_t code = A32(0);
    log_line("the game ended with code %u", code);
    api_ended();
    paths_forget_texts();
    hle_exit((int)code);
}

#define FIRST_SEED 2007

FUNCTION(GetTickCount, 0)
{
    static bool sets_seed = true;
    uint32_t now = options.repeatable && sets_seed ? FIRST_SEED : film_ticks();
    sets_seed = false;
    RETURN(now);
}

FUNCTION(timeGetTime, 0)
{
    RETURN(film_ticks());
}

FUNCTION(QueryPerformanceCounter, 1)
{
    film_skip_gap();
    uint64_t now = film_nanoseconds() / SDL_NS_PER_US;
    if (A32(0)) {
        MEM32(A32(0)) = (uint32_t)now;
        MEM32(A32(0) + 4) = (uint32_t)(now >> 32);
    }
    RETURN(1);
}

static void follow_film(void)
{
    static const win32hle_shim test[] = {ENTRY(GetTickCount), ENTRY(timeGetTime), ENTRY(QueryPerformanceCounter), {0}};
    static const win32hle_shim usual[] = {ENTRY(QueryPerformanceCounter), {0}};
    if (options.seconds || !options.original)
        win32hle_register(options.seconds ? test : usual);
}

void imports_install(void)
{
    static const win32hle_shim functions[] = {
        ENTRY(CreateFileA), ENTRY(ReadFile), ENTRY(SetFilePointer), ENTRY(CloseHandle), ENTRY(GetLogicalDriveStringsA), ENTRY(GetDriveTypeA), ENTRY(SHGetSpecialFolderPathA), ENTRY(GetModuleFileNameA), ENTRY(SetUnhandledExceptionFilter), ENTRY(GetACP),
        ENTRY(MultiByteToWideChar), ENTRY(WideCharToMultiByte), ENTRY(GetDateFormatW), ENTRY(GetTimeFormatW), ENTRY(TerminateThread), ENTRY(ExitProcess), {0}};
    follow_film();
    win32hle_register(functions);
}

bool imports_are_quick(uint32_t address)
{
    (void)address;
    return true;
}
