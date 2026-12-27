#include "vtable.h"

#include <windows.h>

void vtable_replace(void **slot, void *function)
{
#ifdef _WIN32
    DWORD protection;
    if (*slot == function || !VirtualProtect(slot, sizeof *slot, PAGE_EXECUTE_READWRITE, &protection))
        return;
    *slot = function;
    VirtualProtect(slot, sizeof *slot, protection, &protection);
#else
    *slot = function;
#endif
}
