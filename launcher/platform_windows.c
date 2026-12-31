#include "platform.h"

#include <windows.h>
#include <shellapi.h>
#include <winhttp.h>

#include "hidden.h"
#include "log.h"

#define PIECE 65536
#define PATIENCE 20000
#define DONE_CODE 200
#define PATH 1024

bool platform_data_folder(char *folder, size_t size)
{
    DWORD length = GetEnvironmentVariableA("LOCALAPPDATA", folder, (DWORD)size);
    return length && length < size;
}

bool platform_saves_folder(char *folder, size_t size)
{
    return platform_data_folder(folder, size);
}

bool platform_full_path(const char *from, char *path, size_t size)
{
    DWORD length = GetFullPathNameA(from, (DWORD)size, path, NULL);
    return length && length < size;
}

int platform_headless(void)
{
    int code = 0;
    return hidden_start(&code) ? -1 : code;
}

bool platform_wants_calm(void)
{
    BOOL animated = TRUE;
    SystemParametersInfoA(SPI_GETCLIENTAREAANIMATION, 0, &animated, 0);
    return !animated;
}

typedef struct {
    DWORD process;
    bool found;
} search_t;

static BOOL CALLBACK find_window(HWND window, LPARAM data)
{
    search_t *search = (search_t *)data;
    DWORD owner;
    GetWindowThreadProcessId(window, &owner);
    search->found = owner == search->process && IsWindowVisible(window);
    return !search->found;
}

static DWORD number_of(SDL_Process *process)
{
    return (DWORD)SDL_GetNumberProperty(SDL_GetProcessProperties(process), SDL_PROP_PROCESS_PID_NUMBER, 0);
}

bool platform_has_window(SDL_Process *process)
{
    search_t search = {number_of(process), false};
    EnumWindows(find_window, (LPARAM)&search);
    return search.found;
}

void platform_step_back(SDL_Process *process)
{
    HANDLE handle = OpenProcess(PROCESS_SET_INFORMATION, FALSE, number_of(process));
    if (handle) {
        SetPriorityClass(handle, IDLE_PRIORITY_CLASS);
        CloseHandle(handle);
    }
}

bool platform_set_time(const char *path, SDL_Time time)
{
    Uint32 low, high;
    SDL_TimeToWindows(time, &low, &high);
    FILETIME stamp = {low, high};
    HANDLE file = CreateFileA(path, FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    bool ok = file != INVALID_HANDLE_VALUE && SetFileTime(file, NULL, NULL, &stamp);
    if (file != INVALID_HANDLE_VALUE)
        CloseHandle(file);
    return ok;
}

bool platform_is_written(const char *path)
{
    HANDLE alone = CreateFileA(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (alone == INVALID_HANDLE_VALUE)
        return false;
    CloseHandle(alone);
    return true;
}

bool platform_make_program(const char *path)
{
    return path != NULL;
}

bool platform_has_space(const char *folder, Uint64 bytes)
{
    ULARGE_INTEGER left;
    return !GetDiskFreeSpaceExA(folder, &left, NULL, NULL) || left.QuadPart > bytes;
}

bool platform_delete_folder(const char *folder, bool for_good)
{
    WCHAR path[PATH] = {0}, whole[PATH] = {0};
    if (!MultiByteToWideChar(CP_UTF8, 0, folder, -1, path, PATH) || !GetFullPathNameW(path, PATH - 1, whole, NULL))
        return false;
    SHFILEOPSTRUCTW asked = {
        .wFunc = FO_DELETE, .pFrom = whole, .fFlags = (FILEOP_FLAGS)(FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT | (for_good ? 0 : FOF_ALLOWUNDO))};
    return !SHFileOperationW(&asked) && !asked.fAnyOperationsAborted;
}

int platform_drives(drive_t *drives, int most)
{
    int count = 0;
    DWORD letters = GetLogicalDrives();
    UINT mode = SetErrorMode(SEM_FAILCRITICALERRORS);
    for (int i = 0; i < 26 && count < most; i++) {
        char path[] = {(char)('A' + i), ':', '\\', 0};
        if (!(letters & 1u << i) || GetDriveTypeA(path) != DRIVE_CDROM)
            continue;
        drive_t *drive = &drives[count++];
        SDL_strlcpy(drive->path, path, sizeof drive->path);
        if (!GetVolumeInformationA(path, drive->label, sizeof drive->label, NULL, NULL, NULL, NULL, 0))
            drive->label[0] = 0;
    }
    SetErrorMode(mode);
    return count;
}

int platform_old_places(char (*places)[512], int most)
{
    int count = 0;
    DWORD letters = GetLogicalDrives();
    for (int i = 0; i < 26 && count < most; i++) {
        const char path[] = {(char)('A' + i), ':', '\\', 0};
        if (letters & 1u << i && GetDriveTypeA(path) == DRIVE_FIXED)
            SDL_snprintf(places[count++], sizeof places[0], "%c:", 'A' + i);
    }
    return count;
}

static bool fail(const char *step, const char *url)
{
    log_line("download: %s failed for %s, %lu", step, url, GetLastError());
    return false;
}

static bool copy(HINTERNET request, HANDLE file, transfer_t *transfer)
{
    static char piece[PIECE];
    DWORD read, written;
    while (!SDL_GetAtomicInt(&transfer->stop)) {
        if (!WinHttpReadData(request, piece, sizeof piece, &read))
            return false;
        if (!read)
            return true;
        if (!WriteFile(file, piece, read, &written, NULL) || written != read)
            return false;
        SDL_AddAtomicInt(&transfer->bytes, (int)read);
    }
    return false;
}

static bool request_file(HINTERNET session, const char *url, HANDLE file, transfer_t *transfer)
{
    wchar_t wide[600], host[200], path[400];
    URL_COMPONENTS parts = {.dwStructSize = sizeof parts, .lpszHostName = host, .dwHostNameLength = 200, .lpszUrlPath = path, .dwUrlPathLength = 400};
    DWORD code = 0, size = sizeof code;
    if (!MultiByteToWideChar(CP_UTF8, 0, url, -1, wide, 600) || !WinHttpCrackUrl(wide, 0, 0, &parts))
        return fail("reading the address", url);
    HINTERNET server = WinHttpConnect(session, host, parts.nPort, 0);
    HINTERNET request = server ? WinHttpOpenRequest(server, L"GET", path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE) : NULL;
    bool ok = request && WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && WinHttpReceiveResponse(request, NULL) &&
              WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &code, &size, NULL);
    ok = ok ? code == DONE_CODE || fail("the answer", url) : fail("connecting", url);
    ok = ok && (copy(request, file, transfer) || SDL_GetAtomicInt(&transfer->stop) || fail("loading", url));
    if (request)
        WinHttpCloseHandle(request);
    if (server)
        WinHttpCloseHandle(server);
    return ok && !SDL_GetAtomicInt(&transfer->stop);
}

bool platform_fetch(const char *url, const char *path, transfer_t *transfer)
{
    HANDLE file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return fail("writing", path);
    HINTERNET session = WinHttpOpen(L"Mozilla/5.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, NULL, NULL, 0);
    if (session)
        WinHttpSetTimeouts(session, PATIENCE, PATIENCE, PATIENCE, PATIENCE);
    bool ok = session && request_file(session, url, file, transfer);
    if (session)
        WinHttpCloseHandle(session);
    CloseHandle(file);
    return ok;
}
