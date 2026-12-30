// From The Found Expedition by fthomys, https://github.com/fthomys/the-found-expedition
// License: GPL-3.0-or-later. Changed for this project on 2026-12-27.
#include "discord.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <errno.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

#include <SDL3/SDL.h>

#include "film.h"
#include "log.h"
#include "options.h"
#include "pad_state.h"
#include "settings.h"
#include "words.h"

#define ABOUT "Season Riders Recompiled"
#define PICTURE "horseshoe"

enum { HANDSHAKE, FRAME, CLOSE, PING, PONG };
enum { LOOK_MS = 250, RETRY_MS = 20000, ANSWER_MS = 3000, LINE = 128, MESSAGE = 4096, LONGEST_ANSWER = 65536, LATELY = 1500 };

static SDL_Mutex *lock;
static struct {
    char details[LINE], state[LINE];
    unsigned version;
} wanted;
static int64_t started;

void discord_show(const char *details, const char *state)
{
    if (!lock)
        return;
    SDL_LockMutex(lock);
    if (strcmp(wanted.details, details) || strcmp(wanted.state, state)) {
        SDL_utf8strlcpy(wanted.details, details, sizeof wanted.details);
        SDL_utf8strlcpy(wanted.state, state, sizeof wanted.state);
        wanted.version++;
    }
    SDL_UnlockMutex(lock);
}

#ifdef _WIN32
typedef HANDLE Pipe;
#define NO_PIPE INVALID_HANDLE_VALUE

static Pipe pipe_open(const char *path)
{
    return CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
}

static void pipe_close(Pipe pipe)
{
    CloseHandle(pipe);
}

static bool pipe_write(Pipe pipe, const void *data, size_t size)
{
    DWORD written;

    return WriteFile(pipe, data, (DWORD)size, &written, NULL) && written == size;
}

static int pipe_wait(Pipe pipe, int milliseconds)
{
    const uint64_t end = SDL_GetTicks() + (uint64_t)milliseconds;
    DWORD there;

    while (PeekNamedPipe(pipe, NULL, 0, NULL, &there, NULL)) {
        if (there)
            return there > LONGEST_ANSWER ? LONGEST_ANSWER : (int)there;
        if (SDL_GetTicks() >= end)
            return 0;
        SDL_Delay(5);
    }
    return -1;
}

static int pipe_read(Pipe pipe, void *data, size_t size)
{
    DWORD read;

    return ReadFile(pipe, data, (DWORD)size, &read, NULL) ? (int)read : -1;
}

static unsigned long process_id(void)
{
    return GetCurrentProcessId();
}
#else
typedef int Pipe;
#define NO_PIPE (-1)

static Pipe pipe_open(const char *path)
{
    struct sockaddr_un address = { .sun_family = AF_UNIX };
    const int pipe = strlen(path) < sizeof address.sun_path ? socket(AF_UNIX, SOCK_STREAM, 0) : -1;

    if (pipe < 0)
        return NO_PIPE;
    strcpy(address.sun_path, path);
    if (connect(pipe, (struct sockaddr *)&address, sizeof address)) {
        close(pipe);
        return NO_PIPE;
    }
#ifdef SO_NOSIGPIPE
    setsockopt(pipe, SOL_SOCKET, SO_NOSIGPIPE, &(int){ 1 }, sizeof(int));
#endif
    return pipe;
}

static void pipe_close(Pipe pipe)
{
    close(pipe);
}

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

static bool pipe_write(Pipe pipe, const void *data, size_t size)
{
    const char *at = data;

    while (size) {
        const ssize_t sent = send(pipe, at, size, MSG_NOSIGNAL);

        if (sent < 0 && errno == EINTR)
            continue;
        if (sent <= 0)
            return false;
        at += sent;
        size -= (size_t)sent;
    }
    return true;
}

static int pipe_wait(Pipe pipe, int milliseconds)
{
    struct pollfd on = { pipe, POLLIN, 0 };
    int ready;

    while ((ready = poll(&on, 1, milliseconds)) < 0 && errno == EINTR)
        ;
    return ready > 0 ? LONGEST_ANSWER : ready;
}

static int pipe_read(Pipe pipe, void *data, size_t size)
{
    ssize_t got;

    while ((got = read(pipe, data, size)) < 0 && errno == EINTR)
        ;
    return got > 0 ? (int)got : -1;
}

static unsigned long process_id(void)
{
    return (unsigned long)getpid();
}
#endif

static bool read_all(Pipe pipe, void *data, size_t size, uint64_t end)
{
    char *at = data;

    while (size) {
        const uint64_t now = SDL_GetTicks();
        const int there = now < end ? pipe_wait(pipe, (int)(end - now)) : 0;
        const int got = there > 0 ? pipe_read(pipe, at, SDL_min(size, (size_t)there)) : -1;

        if (got <= 0)
            return false;
        at += got;
        size -= (size_t)got;
    }
    return true;
}

static bool send_message(Pipe pipe, uint32_t kind, const char *json)
{
    const uint32_t length = (uint32_t)strlen(json);
    const uint32_t head[2] = { SDL_Swap32LE(kind), SDL_Swap32LE(length) };
    char message[sizeof head + MESSAGE];

    if (length > MESSAGE)
        return false;
    memcpy(message, head, sizeof head);
    memcpy(message + sizeof head, json, length);
    return pipe_write(pipe, message, sizeof head + length);
}

static int read_message(Pipe pipe, int milliseconds, uint32_t *kind, char *json, size_t size)
{
    const int there = pipe_wait(pipe, milliseconds);
    const uint64_t end = SDL_GetTicks() + ANSWER_MS;
    uint32_t head[2];
    size_t length, kept;
    char rest[256];

    if (there <= 0)
        return there;
    if (!read_all(pipe, head, sizeof head, end))
        return -1;
    *kind = SDL_Swap32LE(head[0]);
    length = SDL_Swap32LE(head[1]);
    kept = SDL_min(length, size - 1);
    if (length > LONGEST_ANSWER || !read_all(pipe, json, kept, end))
        return -1;
    json[kept] = 0;
    for (length -= kept; length; length -= SDL_min(length, sizeof rest))
        if (!read_all(pipe, rest, SDL_min(length, sizeof rest), end))
            return -1;
    return 1;
}

static Pipe try_numbers(const char *start)
{
    for (int i = 0; i < 10; i++) {
        char path[512];
        Pipe pipe;

        SDL_snprintf(path, sizeof path, "%sdiscord-ipc-%d", start, i);
        if ((pipe = pipe_open(path)) != NO_PIPE)
            return pipe;
    }
    return NO_PIPE;
}

static Pipe find_app(void)
{
    const char *stand_in = getenv("SR_DISCORD");

    if (stand_in)
        return try_numbers(stand_in);
#ifdef _WIN32
    return try_numbers("\\\\.\\pipe\\");
#else
    {
        static const char *const inside[] = { "", "app/com.discordapp.Discord/", "snap.discord/",
                                              ".flatpak/dev.vencord.Vesktop/xdg-run/" };
        const char *const folders[] = { getenv("XDG_RUNTIME_DIR"), getenv("TMPDIR"), "/tmp" };

        for (size_t i = 0; i < SDL_arraysize(folders); i++)
            for (size_t j = 0; folders[i] && j < SDL_arraysize(inside); j++) {
                char start[400];
                Pipe pipe;

                SDL_snprintf(start, sizeof start, "%s/%s", folders[i], inside[j]);
                if ((pipe = try_numbers(start)) != NO_PIPE)
                    return pipe;
            }
        return NO_PIPE;
    }
#endif
}

static Pipe connect_app(void)
{
    const Pipe pipe = find_app();
    char answer[1024];
    uint32_t kind;

    if (pipe == NO_PIPE)
        return NO_PIPE;
    if (send_message(pipe, HANDSHAKE, "{\"v\":1,\"client_id\":\"" SR_DISCORD_APPLICATION "\"}")
        && read_message(pipe, ANSWER_MS, &kind, answer, sizeof answer) == 1 && kind == FRAME) {
        log_line("Discord is connected");
        return pipe;
    }
    pipe_close(pipe);
    return NO_PIPE;
}

static void add_text(char *json, size_t size, const char *name, const char *text)
{
    size_t at = strlen(json);

    if (!*text)
        return;
    at += (size_t)SDL_snprintf(json + at, size - at, ",\"%s\":\"", name);
    for (; *text && at + 4 < size; text++) {
        if (*text == '"' || *text == '\\')
            json[at++] = '\\';
        if ((unsigned char)*text >= ' ')
            json[at++] = *text;
    }
    SDL_snprintf(json + at, size - at, "\"");
}

static bool send_activity(Pipe pipe, const char *details, const char *state)
{
    static unsigned number;
    char json[MESSAGE], lines[1024] = "";

    add_text(lines, sizeof lines, "details", details);
    add_text(lines, sizeof lines, "state", state);
    SDL_snprintf(json, sizeof json,
                 "{\"cmd\":\"SET_ACTIVITY\",\"nonce\":\"%u\",\"args\":{\"pid\":%lu,\"activity\":{"
                 "\"timestamps\":{\"start\":%lld}%s,"
                 "\"assets\":{\"large_image\":\"" PICTURE "\",\"large_text\":\"" ABOUT "\"}}}}",
                 ++number, process_id(), (long long)started, lines);
    return send_message(pipe, FRAME, json);
}

static bool read_answers(Pipe pipe)
{
    char json[MESSAGE];
    uint32_t kind;
    int got;

    while ((got = read_message(pipe, 0, &kind, json, sizeof json)) == 1) {
        if (kind == CLOSE || (kind == PING && !send_message(pipe, PONG, json)))
            return false;
        if (kind == FRAME && strstr(json, "\"evt\":\"ERROR\""))
            log_line("Discord: %s", json);
    }
    return got == 0;
}

static int SDLCALL work(void *unused)
{
    Pipe pipe = NO_PIPE;
    uint64_t next_try = 0;
    unsigned shown = 0;

    (void)unused;
    for (;; SDL_Delay(LOOK_MS)) {
        char details[LINE], state[LINE];
        unsigned version;
        bool works;

        SDL_LockMutex(lock);
        SDL_strlcpy(details, wanted.details, sizeof details);
        SDL_strlcpy(state, wanted.state, sizeof state);
        version = wanted.version;
        SDL_UnlockMutex(lock);

        if (!settings.discord || !version) {
            if (pipe != NO_PIPE)
                pipe_close(pipe);
            pipe = NO_PIPE;
            next_try = 0;
            continue;
        }
        if (pipe == NO_PIPE) {
            if (SDL_GetTicks() < next_try)
                continue;
            next_try = SDL_GetTicks() + RETRY_MS;
            if ((pipe = connect_app()) == NO_PIPE)
                continue;
            shown = 0;
        }
        works = read_answers(pipe);
        if (works && shown != version) {
            works = send_activity(pipe, details, state);
            shown = version;
        }
        if (!works) {
            pipe_close(pipe);
            pipe = NO_PIPE;
            log_line("Discord is gone");
        }
    }
}

void discord_start(bool hidden)
{
    if (!getenv("SR_DISCORD") && (hidden || !SR_DISCORD_APPLICATION[0]))
        return;
    started = (int64_t)time(NULL);
    lock = SDL_CreateMutex();
    SDL_Thread *thread = lock ? SDL_CreateThread(work, "discord", NULL) : NULL;
    if (!thread)
        log_line("Discord: %s", SDL_GetError());
    SDL_DetachThread(thread);
}

const char *discord_game_name(const char *folder)
{
    static const char *const names[][2] = {{"autumn", "Autumn Riders"}, {"winter", "Winter Riders"}, {"spring", "Spring Riders"}, {"summer", "Summer Riders"}};
    const char *last = folder;
    for (const char *at = folder; *at; at++)
        if ((*at == '\\' || *at == '/') && at[1])
            last = at + 1;
    for (size_t i = 0; i < SDL_arraysize(names); i++)
        if (!SDL_strncasecmp(last, names[i][0], strlen(names[i][0])))
            return names[i][1];
    return "";
}

void discord_frame(void)
{
    static uint64_t next;
    uint64_t now = SDL_GetTicks();
    if (!lock || now < next)
        return;
    next = now + LATELY;
    bool outside = !pad_state.world_seen || film_ticks() - pad_state.world_seen > LATELY;
    discord_show(discord_game_name(options.game), word(outside ? WORD_IN_MENU : pad_state_riding() ? WORD_RIDING : WORD_ON_FOOT));
}
