#include "effects_inner.h"

#include <math.h>
#include <string.h>

#pragma code_seg(".r9$m")

#define LOWEST 0.64f
#define AHEAD 0.7f
#define BEHIND 250.0f

void sun_find(const D3DVECTOR *light)
{
    float way[3] = {-light->x, -light->y, -light->z}, length = sqrtf(effects_dot(way, way)), flat = sqrtf(way[0] * way[0] + way[2] * way[2]), *sun = effects_scene.to_sun;
    if (length <= 0.0f || way[1] <= 0.0f) {
        sun[0] = sun[2] = 0.0f;
        sun[1] = 1.0f;
        memcpy(effects_scene.sun_shown, sun, sizeof effects_scene.sun_shown);
        return;
    }
    for (int i = 0; i < 3; i++)
        sun[i] = effects_scene.sun_shown[i] = way[i] / length;
    if (sun[1] >= LOWEST || flat <= 0.0f)
        return;
    float wide = sqrtf(1.0f - LOWEST * LOWEST) / flat;
    sun[0] = way[0] * wide;
    sun[1] = LOWEST;
    sun[2] = way[2] * wide;
}

static void aim(sun_t *sun, int part)
{
    const float *to_sun = effects_scene.to_sun, *eye = effects_scene.eye, reach = sun->reach[part];
    const D3DMATRIX *view = &effects_scene.view;
    float right[3] = {to_sun[2], 0.0f, -to_sun[0]}, length = sqrtf(effects_dot(right, right)), ahead[3] = {view->m[0][2], 0.0f, view->m[2][2]}, forward = sqrtf(effects_dot(ahead, ahead)), middle[3];
    if (length < 0.001f) {
        right[0] = length = 1.0f;
        right[2] = 0.0f;
    }
    for (int i = 0; i < 3; i++) {
        right[i] /= length;
        middle[i] = eye[i] + (forward > 0.0f ? ahead[i] / forward : 0.0f) * reach * AHEAD;
    }
    const float up[3] = {to_sun[1] * right[2] - to_sun[2] * right[1], to_sun[2] * right[0] - to_sun[0] * right[2], to_sun[0] * right[1] - to_sun[1] * right[0]};
    float texel = 2.0f * reach / (float)sun->size, across = floorf(effects_dot(middle, right) / texel) * texel, along = floorf(effects_dot(middle, up) / texel) * texel, deep = reach * 2.0f + BEHIND,
          away = floorf(effects_dot(middle, to_sun));
    D3DMATRIX *m = &sun->space[part];
    memset(m, 0, sizeof *m);
    for (int i = 0; i < 3; i++) {
        m->m[i][0] = right[i] / reach;
        m->m[i][1] = up[i] / reach;
        m->m[i][2] = -to_sun[i] / (2.0f * deep);
    }
    m->m[3][0] = -across / reach;
    m->m[3][1] = -along / reach;
    m->m[3][2] = away / (2.0f * deep) + 0.5f;
    m->m[3][3] = 1.0f;
}

void sun_aim(sun_t *sun, strength_t strength)
{
    static const struct {
        int parts, size;
        float reach[SUN_PARTS];
    } ways[STRENGTHS] = {[STRENGTH_LIGHT] = {1, 1536, {25.0f}}, [STRENGTH_MEDIUM] = {2, 2048, {12.0f, 50.0f}}, [STRENGTH_HIGH] = {3, 2048, {10.0f, 34.0f, 90.0f}}, [STRENGTH_ULTRA] = {3, 3072, {11.0f, 42.0f, 150.0f}}};
    sun->parts = ways[strength].parts;
    sun->size = ways[strength].size;
    memcpy(sun->reach, ways[strength].reach, sizeof sun->reach);
    for (int i = 0; i < sun->parts; i++)
        aim(sun, i);
}
