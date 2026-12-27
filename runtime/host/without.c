#include "original.h"
#include "profile.h"
#include "reshade.h"
#include "test_run.h"
#include "trace9.h"

void original_compare(comparison_t *comparison, recomp_func_t lifted)
{
    (void)comparison;
    lifted();
}

void original_report(const comparison_t *comparison)
{
    (void)comparison;
}

void profile_start(HANDLE thread)
{
    (void)thread;
}

void profile_report(void)
{
}

void trace9_start(IDirect3DDevice9 *device)
{
    (void)device;
}

void trace9_report(void)
{
}

#ifndef _WIN32
bool reshade_load(void)
{
    return false;
}

bool reshade_loaded(void)
{
    return false;
}
#endif
