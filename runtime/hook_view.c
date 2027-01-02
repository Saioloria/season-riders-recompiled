#include <math.h>
#include <windows.h>

#include "hooks.h"
#include "options.h"

#define RENDERER_ANGLE 0xA8
#define RENDERER_ASPECT 0xAC
#define SHARE 0.55f
#define SPARE 0.175f
#define RIGHT_ANGLE 1.57079633f

static float fitting_aspect(float angle, float aspect)
{
    float limit = angle * aspect * SHARE, needed = atanf(aspect * tanf(angle / 2.0f)) + SPARE;
    if (limit <= RIGHT_ANGLE || RIGHT_ANGLE * 2.0f - limit >= needed)
        return aspect;
    return min(needed, RIGHT_ANGLE) / (angle * SHARE);
}

void hook_view_limits(void)
{
    uint32_t aspect = g_ecx + RENDERER_ASPECT;
    float usual = MEMF(aspect);
    if (!options.original)
        MEMF(aspect) = fitting_aspect(MEMF(g_ecx + RENDERER_ANGLE), usual);
    lifted_view_limits();
    MEMF(aspect) = usual;
}
