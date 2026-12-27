#include <stdbool.h>
#include <string.h>

#include "game_fixes.h"
#include "guest.h"
#include "hooks.h"
#include "log.h"
#include "menu_extras.h"
#include "options.h"

#define OURS "recomp "
#define ARGUMENTS 2
#define FIND_ARGUMENTS 3
#define KNOWN 4096

static const char *running;

static bool is_new(const char *path)
{
    static uint32_t known[KNOWN];
    static int count;
    uint32_t mark = 2166136261u;
    for (const char *c = path; *c; c++)
        mark = (mark ^ (uint8_t)*c) * 16777619u;
    for (int i = 0; i < count; i++)
        if (known[i] == mark)
            return false;
    if (count < KNOWN)
        known[count++] = mark;
    return true;
}

void hook_find_object(void)
{
    uint32_t stack = g_esp, object = g_ecx, arguments[1 + FIND_ARGUMENTS];
    for (int i = 0; i <= FIND_ARGUMENTS; i++)
        arguments[i] = MEM32(stack + i * 4);
    const char *path = (const char *)guest_pointer(arguments[1]);
    lifted_find_object();
    int shorter = 0;
    const char *spare = g_eax ? NULL : game_fixes_path(path, &shorter);
    if (spare) {
        uint32_t end = g_esp;
        for (int i = 0; i <= FIND_ARGUMENTS; i++)
            MEM32(stack + i * 4) = arguments[i];
        MEM32(stack + 4) = guest_keep(spare, strlen(spare) + 1);
        g_esp = stack;
        g_ecx = object;
        lifted_find_object();
        g_esp = end;
        if (g_eax && arguments[3])
            MEM32(arguments[3]) -= shorter;
    }
    if (options.seconds && running && !g_eax && path && *path && is_new(path)) {
        const char *place = strstr(running, path);
        place = place && place - running > 60 ? place - 60 : running;
        log_line("script: there is no %s, wanted by \"%.200s\"", path, place);
    }
}

void hook_run_script(void)
{
    const char *text = (const char *)guest_pointer(MEM32(g_esp + 4));
    uint32_t object = g_ecx;
    if (options.original || !text || strncmp(text, OURS, strlen(OURS))) {
        const char *before = running, *fixed = game_fixes_script(text);
        running = text;
        if (fixed != text)
            MEM32(g_esp + 4) = guest_keep(fixed, strlen(fixed) + 1);
        lifted_run_script();
        running = before;
        return;
    }
    uint32_t stack = g_esp;
    if (options.seconds)
        log_line("own script: %s", text);
    menu_extras_command(object, text + strlen(OURS));
    g_esp = stack + 4 + ARGUMENTS * 4;
    g_eax = 1;
}
