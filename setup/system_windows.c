#define COBJMACROS
#include "system.h"

#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <SDL3/SDL.h>
#include <stdio.h>

#include "log.h"
#include "options.h"

#define KEY L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\SeasonRidersRecompiled"
#define LONGEST 1024

static void widen(const char *text, wchar_t *wide)
{
    MultiByteToWideChar(CP_UTF8, 0, text, -1, wide, LONGEST);
    for (wchar_t *c = wide; *c; c++)
        if (*c == L'/')
            *c = L'\\';
}

static void narrow(const wchar_t *wide, char *text, size_t size)
{
    WideCharToMultiByte(CP_UTF8, 0, wide, -1, text, (int)size, NULL, NULL);
}

static bool known_folder(const KNOWNFOLDERID *id, const char *test_name, wchar_t *path)
{
    wchar_t *found;
    if (options.seconds) {
        char folder[LONGEST];
        SDL_snprintf(folder, sizeof folder, "%s/%s", options.user, test_name);
        widen(folder, path);
        return SDL_CreateDirectory(folder);
    }
    if (FAILED(SHGetKnownFolderPath(id, 0, NULL, &found)))
        return false;
    wcscpy_s(path, LONGEST, found);
    CoTaskMemFree(found);
    return true;
}

bool system_folder(char *folder, size_t size)
{
    wchar_t path[LONGEST];
    if (!known_folder(&FOLDERID_UserProgramFiles, "programs", path) &&
        !known_folder(&FOLDERID_LocalAppData, "programs", path))
        return false;
    char base[LONGEST];
    narrow(path, base, sizeof base);
    SDL_snprintf(folder, size, "%s\\" PRODUCT, base);
    return true;
}

static HKEY root_key(void)
{
    HKEY key = NULL;
    if (!options.seconds)
        return HKEY_CURRENT_USER;
    wchar_t file[LONGEST];
    char path[LONGEST];
    SDL_snprintf(path, sizeof path, "%s/registry.dat", options.user);
    widen(path, file);
    return RegLoadAppKeyW(file, &key, KEY_ALL_ACCESS, 0, 0) == ERROR_SUCCESS ? key : NULL;
}

static void leave_key(HKEY key)
{
    if (options.seconds && key)
        RegCloseKey(key);
}

bool system_installed(char *folder, size_t size)
{
    wchar_t path[LONGEST] = L"";
    DWORD bytes = sizeof path;
    HKEY root = root_key();
    bool found = root && RegGetValueW(root, KEY, L"InstallLocation", RRF_RT_REG_SZ, NULL, path, &bytes) == ERROR_SUCCESS;
    leave_key(root);
    if (found)
        narrow(path, folder, size);
    return found && path[0];
}

static bool shortcut_place(bool desktop, wchar_t *path)
{
    if (!known_folder(desktop ? &FOLDERID_Desktop : &FOLDERID_Programs, desktop ? "desktop" : "menu", path))
        return false;
    wcscat_s(path, LONGEST, L"\\" L"Season Riders Recompiled.lnk");
    return true;
}

bool system_has_shortcut(bool desktop)
{
    wchar_t place[LONGEST];
    return shortcut_place(desktop, place) && GetFileAttributesW(place) != INVALID_FILE_ATTRIBUTES;
}

static bool write_shortcut(bool desktop, const wchar_t *folder)
{
    wchar_t program[LONGEST], place[LONGEST];
    IShellLinkW *link = NULL;
    IPersistFile *file = NULL;
    bool ok = shortcut_place(desktop, place) &&
              SUCCEEDED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&link));
    if (!ok)
        return false;
    swprintf_s(program, LONGEST, L"%s\\%hs", folder, PROGRAM);
    IShellLinkW_SetPath(link, program);
    IShellLinkW_SetWorkingDirectory(link, folder);
    IShellLinkW_SetDescription(link, L"Season Riders Recompiled");
    ok = SUCCEEDED(IShellLinkW_QueryInterface(link, &IID_IPersistFile, (void **)&file)) && SUCCEEDED(IPersistFile_Save(file, place, TRUE));
    if (file)
        IPersistFile_Release(file);
    IShellLinkW_Release(link);
    return ok;
}

static void put_text(HKEY key, const wchar_t *name, const wchar_t *text)
{
    RegSetValueExW(key, name, 0, REG_SZ, (const BYTE *)text, (DWORD)((wcslen(text) + 1) * sizeof *text));
}

static bool write_entry(const wchar_t *folder, DWORD kilobytes)
{
    wchar_t text[LONGEST];
    DWORD one = 1;
    HKEY root = root_key(), key;
    if (!root || RegCreateKeyExW(root, KEY, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &key, NULL) != ERROR_SUCCESS)
        return false;
    put_text(key, L"DisplayName", L"Season Riders Recompiled");
    put_text(key, L"DisplayVersion", L"" SR_VERSION);
    put_text(key, L"InstallLocation", folder);
    swprintf_s(text, LONGEST, L"%s\\%hs", folder, PROGRAM);
    put_text(key, L"DisplayIcon", text);
    swprintf_s(text, LONGEST, L"\"%s\\%hs\" --remove", folder, SETUP_PROGRAM);
    put_text(key, L"UninstallString", text);
    RegSetValueExW(key, L"EstimatedSize", 0, REG_DWORD, (const BYTE *)&kilobytes, sizeof kilobytes);
    RegSetValueExW(key, L"NoModify", 0, REG_DWORD, (const BYTE *)&one, sizeof one);
    RegSetValueExW(key, L"NoRepair", 0, REG_DWORD, (const BYTE *)&one, sizeof one);
    RegCloseKey(key);
    leave_key(root);
    return true;
}

bool system_add(const char *folder, bool desktop, bool menu, unsigned kilobytes)
{
    wchar_t wide[LONGEST], place[LONGEST];
    const bool wanted[] = {desktop, menu};
    bool ok = SUCCEEDED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED));
    widen(folder, wide);
    for (int i = 0; i < 2 && ok; i++) {
        if (wanted[i])
            ok = write_shortcut(i == 0, wide);
        else if (shortcut_place(i == 0, place))
            DeleteFileW(place);
    }
    CoUninitialize();
    return ok && write_entry(wide, kilobytes);
}

void system_forget(void)
{
    wchar_t place[LONGEST];
    for (int i = 0; i < 2; i++)
        if (shortcut_place(i == 0, place))
            DeleteFileW(place);
    HKEY root = root_key();
    if (root)
        RegDeleteTreeW(root, KEY);
    leave_key(root);
}

bool system_open(const char *folder)
{
    wchar_t program[LONGEST], wide[LONGEST];
    widen(folder, wide);
    swprintf_s(program, LONGEST, L"%s\\%hs", wide, PROGRAM);
    log_line("open the launcher in %s", folder);
    return options.seconds || (INT_PTR)ShellExecuteW(NULL, NULL, program, NULL, wide, SW_SHOWNORMAL) > 32;
}

bool system_running(const char *folder)
{
    wchar_t program[LONGEST], wide[LONGEST];
    widen(folder, wide);
    swprintf_s(program, LONGEST, L"%s\\%hs", wide, PROGRAM);
    HANDLE file = CreateFileW(program, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (file != INVALID_HANDLE_VALUE)
        CloseHandle(file);
    return file == INVALID_HANDLE_VALUE && GetLastError() != ERROR_FILE_NOT_FOUND && GetLastError() != ERROR_PATH_NOT_FOUND;
}

uint64_t system_space(const char *folder)
{
    wchar_t wide[LONGEST];
    ULARGE_INTEGER left;
    widen(folder, wide);
    return GetDiskFreeSpaceExW(wide, &left, NULL, NULL) ? left.QuadPart : 0;
}

bool system_copy_self(const char *folder, int64_t size)
{
    wchar_t self[LONGEST], wide[LONGEST];
    char target[LONGEST];
    GetModuleFileNameW(NULL, self, LONGEST);
    SDL_snprintf(target, sizeof target, "%s/%s", folder, SETUP_PROGRAM);
    widen(target, wide);
    LARGE_INTEGER end = {.QuadPart = size};
    if (!CopyFileW(self, wide, FALSE))
        return false;
    HANDLE file = size > 0 ? CreateFileW(wide, GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL) : INVALID_HANDLE_VALUE;
    if (file != INVALID_HANDLE_VALUE) {
        if (GetFileSizeEx(file, &end) && end.QuadPart > size) {
            end.QuadPart = size;
            SetFilePointerEx(file, end, NULL, FILE_BEGIN);
            SetEndOfFile(file);
        }
        CloseHandle(file);
    }
    return true;
}

bool system_remove_later(const char *folder)
{
    wchar_t self[LONGEST], target[LONGEST], wide[LONGEST], command[LONGEST * 3];
    STARTUPINFOW start = {.cb = sizeof start};
    PROCESS_INFORMATION process;
    GetModuleFileNameW(NULL, self, LONGEST);
    if (!GetTempPathW(LONGEST, target))
        return false;
    wcscat_s(target, LONGEST, L"season-riders-remove.exe");
    widen(folder, wide);
    swprintf_s(command, SDL_arraysize(command), L"\"%s\" --remove-now \"%s\"", target, wide);
    if (!CopyFileW(self, target, FALSE) || !CreateProcessW(target, command, NULL, NULL, FALSE, 0, NULL, NULL, &start, &process))
        return false;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
}
