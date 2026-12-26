#include <string.h>

#include "hooks.h"
#include "log.h"
#include "menu_extras.h"
#include "options.h"

#define OURS "recomp "
#define ARGUMENTS 2

void hook_run_script(void)
{
    const char *text = (const char *)(uintptr_t)MEM32(g_esp + 4);
    uint32_t object = g_ecx;
    if (options.original || !text || strncmp(text, OURS, strlen(OURS))) {
        lifted_run_script();
        return;
    }
    uint32_t stack = g_esp;
    if (options.seconds)
        log_line("own script: %s", text);
    menu_extras_command(object, text + strlen(OURS));
    g_esp = stack + 4 + ARGUMENTS * 4;
    g_eax = 1;
}
