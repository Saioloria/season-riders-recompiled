#include "downloads.h"

#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <winhttp.h>

#include "hash.h"
#include "log.h"

#define PIECE 65536
#define PATIENCE 20000
#define DONE_CODE 200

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

static bool has_hash(const char *path, const char *wanted)
{
    uint8_t digest[32];
    char text[65];
    if (!hash_file(path, digest))
        return false;
    for (int i = 0; i < 32; i++)
        SDL_snprintf(text + i * 2, 3, "%02x", digest[i]);
    return !SDL_strcasecmp(text, wanted);
}

bool download_is_right(const download_t *what, const char *path)
{
    return !what->sha256 || has_hash(path, what->sha256);
}

bool download_is_there(const download_t *what, const char *path)
{
    SDL_PathInfo info;
    return SDL_GetPathInfo(path, &info) && info.size == (Uint64)what->size;
}

bool download(const download_t *what, const char *path, transfer_t *transfer)
{
    char part[1100];
    SDL_snprintf(part, sizeof part, "%s.part", path);
    HANDLE file = CreateFileA(part, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return fail("writing", part);
    HINTERNET session = WinHttpOpen(L"Mozilla/5.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, NULL, NULL, 0);
    if (session)
        WinHttpSetTimeouts(session, PATIENCE, PATIENCE, PATIENCE, PATIENCE);
    bool ok = session && request_file(session, what->url, file, transfer);
    if (session)
        WinHttpCloseHandle(session);
    CloseHandle(file);
    if (ok && !download_is_right(what, part)) {
        log_line("download: %s is not the file we know", what->url);
        ok = false;
    }
    if (ok) {
        SDL_RemovePath(path);
        ok = SDL_RenamePath(part, path);
    }
    if (!ok)
        SDL_RemovePath(part);
    return ok;
}

bool download_write(const char *path, const void *bytes, size_t size)
{
    char folder[1100];
    SDL_strlcpy(folder, path, sizeof folder);
    char *end = strrchr(folder, '\\');
    if (end)
        *end = 0;
    if (SDL_CreateDirectory(folder) && SDL_SaveFile(path, bytes, size))
        return true;
    log_line("download: cannot write %s: %s", path, SDL_GetError());
    return false;
}

bool download_unpack(const char *path, unpack_t each, void *data)
{
    static SDL_SpinLock turn;
    while (!SDL_TryLockSpinlock(&turn))
        SDL_Delay(20);
    bool ok = package_open(path);
    for (int i = 0; ok && i < package_count(); i++) {
        entry_t entry = package_entry(i);
        size_t length = strlen(entry.name);
        if (!length || entry.name[length - 1] == '/')
            continue;
        void *bytes = package_read(i);
        ok = bytes && each(data, &entry, bytes);
        SDL_free(bytes);
    }
    package_close();
    SDL_UnlockSpinlock(&turn);
    return ok;
}
