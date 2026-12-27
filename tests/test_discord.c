#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "discord.h"
#include "engine_info.h"
#include "recomp_types.h"
#include "settings.h"

const engine_info_t engine_info = {0};
const recomp_dispatch_entry_t recomp_dispatch_table[] = {{0}};
const uint32_t recomp_dispatch_count = 0;

static int failures;

static void expect(const char *what, bool ok)
{
    printf("%s: %s\n", ok ? "ok" : "FAILED", what);
    failures += !ok;
}

static bool take(HANDLE pipe, DWORD *kind, char *json, size_t size)
{
    DWORD head[2] = {0}, got;
    if (!ReadFile(pipe, head, sizeof head, &got, NULL) || got != sizeof head || head[1] >= size)
        return false;
    json[head[1]] = 0;
    *kind = head[0];
    return ReadFile(pipe, json, head[1], &got, NULL) && got == head[1];
}

static void give(HANDLE pipe, const char *json)
{
    DWORD head[2] = {1, (DWORD)strlen(json)}, sent;
    WriteFile(pipe, head, sizeof head, &sent, NULL);
    WriteFile(pipe, json, head[1], &sent, NULL);
}

int main(void)
{
    char prefix[64], path[80], json[4096];
    DWORD kind = 9;
    setvbuf(stdout, NULL, _IONBF, 0);
    expect("the game is recognised by its folder", !strcmp(discord_game_name("C:\\a\\orig\\winter"), "Winter Riders") &&
           !strcmp(discord_game_name("D:/games/autumn/"), "Autumn Riders") && !strcmp(discord_game_name("C:\\else"), ""));
    SDL_snprintf(prefix, sizeof prefix, "\\\\.\\pipe\\sr-test-%lu-", GetCurrentProcessId());
    SDL_snprintf(path, sizeof path, "%sdiscord-ipc-0", prefix);
    SetEnvironmentVariableA("SR_DISCORD", prefix);
    _putenv_s("SR_DISCORD", prefix);
    HANDLE pipe = CreateNamedPipeA(path, PIPE_ACCESS_DUPLEX, PIPE_WAIT, 1, 65536, 65536, 0, NULL);
    settings.discord = true;
    discord_start(true);
    discord_show("Winter Riders", "a \"quoted\" place");
    expect("it connects", ConnectNamedPipe(pipe, NULL) || GetLastError() == ERROR_PIPE_CONNECTED);
    expect("it says hello", take(pipe, &kind, json, sizeof json) && kind == 0 && strstr(json, "\"client_id\""));
    give(pipe, "{\"cmd\":\"DISPATCH\",\"evt\":\"READY\"}");
    expect("it shows the game", take(pipe, &kind, json, sizeof json) && kind == 1 && strstr(json, "\"details\":\"Winter Riders\""));
    expect("quotation marks do not break the message", strstr(json, "\"state\":\"a \\\"quoted\\\" place\"") != NULL);
    discord_show("Winter Riders", "On foot");
    expect("a change is sent", take(pipe, &kind, json, sizeof json) && strstr(json, "\"state\":\"On foot\""));
    settings.discord = false;
    expect("switched off it leaves", !take(pipe, &kind, json, sizeof json) && GetLastError() == ERROR_BROKEN_PIPE);
    printf("%d failures\n", failures);
    return failures ? 1 : 0;
}
