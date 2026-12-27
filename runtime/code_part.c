#include "code.h"
#include "hook_list.h"
#include "hooks.h"

#define ADDRESS(name) extern const uint32_t address_##name;
HOOK_LIST(ADDRESS)

#define ENTRY(name) {lifted_##name##_body, 0},
#define DECLARED(name) void lifted_##name##_body(void);
HOOK_LIST(DECLARED)
static code_hook_t hooks[] = {HOOK_LIST(ENTRY)};


static code_t code = {.version = CODE_VERSION, .info_size = sizeof(engine_info_t), .hook_count = sizeof hooks / sizeof *hooks, .info = &engine_info,
                      .hooks = hooks, .functions = recomp_dispatch_table};

#ifdef _WIN32
__declspec(dllexport)
#else
__attribute__((visibility("default")))
#endif
const code_t *season_riders_code(void)
{
    int i = 0;
#define FILL(name) hooks[i++].address = address_##name;
    HOOK_LIST(FILL)
    code.function_count = recomp_dispatch_count;
    code.host = SR_HOST_STAMP;
    return &code;
}

#ifdef _WIN32
int season_riders_start(void *module, unsigned reason, void *unused)
{
    (void)module;
    (void)reason;
    (void)unused;
    return 1;
}
#endif
