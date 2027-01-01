#include "imports.h"

#include <stdio.h>
#include <string.h>
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>

#include "api.h"
#include "direct3d.h"
#include "display.h"
#include "engine.h"
#include "engine_info.h"
#include "input.h"
#include "hud.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "original.h"
#include "pointer.h"
#include "saving.h"
#include "sound.h"
#include "steady_heap.h"
#include "texts.h"

#define TEST_DRIVE "R:\\"

static const char *disc_path(const char *name, char *buffer)
{
    if (!options.disc[0] || !name || _strnicmp(name, TEST_DRIVE, 3))
        return name;
    snprintf(buffer, MAX_PATH, "%s\\%s", options.disc, name + 3);
    return buffer;
}

static DWORD WINAPI logical_drives(DWORD size, LPSTR names)
{
    if (!options.seconds)
        return GetLogicalDriveStringsA(size, names);
    static const char drives[] = "C:\\\0" TEST_DRIVE "\0";
    DWORD length = options.disc[0] ? 8 : 4;
    if (size <= length)
        return length + 1;
    memcpy(names, drives, length);
    names[length] = 0;
    return length;
}

static UINT WINAPI drive_type(LPCSTR root)
{
    if (!options.seconds)
        return GetDriveTypeA(root);
    return options.disc[0] && !_stricmp(root, TEST_DRIVE) ? DRIVE_CDROM : DRIVE_FIXED;
}

static HANDLE open_texts(const char *name)
{
    char folder[MAX_PATH], path[MAX_PATH];
    if (!GetTempPathA(sizeof folder, folder) || snprintf(path, sizeof path, "%sseason-riders-%lu.pxw", folder, GetCurrentProcessId()) >= (int)sizeof path || !texts_make(name, path))
        return INVALID_HANDLE_VALUE;
    return CreateFileA(path, GENERIC_READ | DELETE, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, NULL);
}

static HANDLE WINAPI create_file(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security,
                                 DWORD disposition, DWORD flags, HANDLE template_file)
{
    char buffer[MAX_PATH], save[MAX_PATH];
    if (access & GENERIC_WRITE)
        name = saving_path(name, save, sizeof save);
    if (access & GENERIC_WRITE)
        saving_keep_before(name);
    HANDLE file = access & GENERIC_WRITE ? INVALID_HANDLE_VALUE : open_texts(name);
    if (file == INVALID_HANDLE_VALUE)
        file = CreateFileA(disc_path(name, buffer), access, share, security, disposition, flags, template_file);
    DWORD error = GetLastError();
    if (!(access & GENERIC_WRITE) && file != INVALID_HANDLE_VALUE)
        saving_was_read(name);
    hud_file(name, (access & GENERIC_WRITE) != 0);
    log_line("file %s %s: %s", access & GENERIC_WRITE ? "write" : "read", name,
             file == INVALID_HANDLE_VALUE ? "failed" : "ok");
    SetLastError(error);
    return file;
}

static BOOL WINAPI special_folder(HWND window, LPSTR path, int folder, BOOL create)
{
    if (options.user[0] && (folder & 0xFF) == CSIDL_LOCAL_APPDATA) {
        strcpy_s(path, MAX_PATH, options.user);
        log_line("user folder %s", path);
        return TRUE;
    }
    return SHGetSpecialFolderPathA(window, path, folder, create);
}

static DWORD WINAPI module_file_name(HMODULE module, LPSTR path, DWORD size)
{
    if (module && (uint32_t)(uintptr_t)module != engine_info.image_base)
        return GetModuleFileNameA(module, path, size);
    return strncpy_s(path, size, options.exe, _TRUNCATE) ? size : (DWORD)strlen(path);
}

static int WINAPI message_box(HWND owner, LPCSTR text, LPCSTR title, UINT type)
{
    log_line("message box \"%s\": %s", title ? title : "", text ? text : "");
    if (options.seconds)
        return IDCANCEL;
    return MessageBoxA(owner, text, title, type);
}

static HINSTANCE WINAPI shell_execute(HWND window, LPCSTR verb, LPCSTR file, LPCSTR parameters, LPCSTR folder,
                                      INT show)
{
    log_line("shell %s %s", file ? file : "", parameters ? parameters : "");
    if (options.seconds)
        return (HINSTANCE)(INT_PTR)33;
    return ShellExecuteA(window, verb, file, parameters, folder, show);
}

static LPTOP_LEVEL_EXCEPTION_FILTER WINAPI set_exception_filter(LPTOP_LEVEL_EXCEPTION_FILTER filter)
{
    (void)filter;
    return NULL;
}

static UINT WINAPI code_page(void)
{
    return engine_text_is_utf8 ? CP_UTF8 : GetACP();
}

static VOID WINAPI exit_process(UINT code)
{
    log_line("the game ended with code %u", code);
    api_ended();
    ExitProcess(code);
}

static void WINAPI enter_section(CRITICAL_SECTION *section)
{
    if (TryEnterCriticalSection(section))
        return;
    int levels = mach_release();
    EnterCriticalSection(section);
    mach_reacquire(levels);
}

static void WINAPI leave_section(CRITICAL_SECTION *section)
{
    LeaveCriticalSection(section);
}

bool imports_are_quick(uint32_t address)
{
    return address == (uint32_t)(ULONG_PTR)enter_section || address == (uint32_t)(ULONG_PTR)leave_section;
}

static void redirect(const char *name, FARPROC function)
{
    native32_redirect(name, (void *)(uintptr_t)function);
}

void imports_install(void)
{
    native32_set_command_line(engine_info.exe_name);
    if (options.verify) {
        steady_heap_install();
        original_install();
    }
    direct3d_find_itself();
    native32_is_quick = recomp_is_import = direct3d_is_quick;
    redirect("EnterCriticalSection", (FARPROC)enter_section);
    redirect("LeaveCriticalSection", (FARPROC)leave_section);
    redirect("CreateFileA", (FARPROC)create_file);
    redirect("GetLogicalDriveStringsA", (FARPROC)logical_drives);
    redirect("GetDriveTypeA", (FARPROC)drive_type);
    redirect("SHGetSpecialFolderPathA", (FARPROC)special_folder);
    redirect("GetModuleFileNameA", (FARPROC)module_file_name);
    redirect("MessageBoxA", (FARPROC)message_box);
    redirect("ShellExecuteA", (FARPROC)shell_execute);
    redirect("SetUnhandledExceptionFilter", (FARPROC)set_exception_filter);
    redirect("GetCursorPos", (FARPROC)pointer_get);
    redirect("SetCursorPos", (FARPROC)pointer_set);
    redirect("DirectInput8Create", (FARPROC)input_create);
    redirect("DirectSoundCreate8", (FARPROC)sound_create);
    redirect("Direct3DCreate9", (FARPROC)direct3d_create);
    redirect("CreateWindowExA", (FARPROC)display_create_window);
    redirect("GetClientRect", (FARPROC)display_client_area);
    redirect("GetACP", (FARPROC)code_page);
    redirect("ExitProcess", (FARPROC)exit_process);
}
