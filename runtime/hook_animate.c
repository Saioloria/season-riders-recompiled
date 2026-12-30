#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <windows.h>

#include "engine_info.h"
#include "four.h"
#include "guest.h"
#include "hooks.h"
#include "log.h"
#include "native32.h"
#include "options.h"
#include "effects_tracks.h"
#include "snow.h"

#define METHOD_LOCK 0x60
#define METHOD_UNLOCK 0x64
#define TOLERANCE 1e-3f

typedef struct {
    float position[3];
    float normal[3];
    uint8_t bones;
    uint8_t unused[3];
    float weights[4];
    uint8_t bone[4];
    uint8_t rest[8];
} source_t;

typedef struct {
    float position[3];
    float normal[3];
    float other[2];
} vertex_t;

typedef struct {
    float row[4][4];
} matrix_t;

typedef struct {
    float position[3];
    float normal[3];
} result_t;

_Static_assert(sizeof(source_t) == 0x38 && offsetof(source_t, weights) == 0x1C && offsetof(source_t, bone) == 0x2C,
               "layout of the game");
_Static_assert(sizeof(vertex_t) == 0x20, "layout of the game");

static unsigned checked, different;
static float largest;

static __m128 rotate(const float *vector, const matrix_t *matrix)
{
    __m128 sum = _mm_mul_ps(_mm_set1_ps(vector[2]), _mm_loadu_ps(matrix->row[2]));
    sum = _mm_add_ps(sum, _mm_mul_ps(_mm_set1_ps(vector[1]), _mm_loadu_ps(matrix->row[1])));
    return _mm_add_ps(sum, _mm_mul_ps(_mm_set1_ps(vector[0]), _mm_loadu_ps(matrix->row[0])));
}

static void store(float *target, __m128 value)
{
    _mm_storel_pi((__m64 *)target, value);
    _mm_store_ss(target + 2, _mm_movehl_ps(value, value));
}

static __m128 normalize(__m128 vector)
{
    float parts[4];
    _mm_storeu_ps(parts, vector);
    float length = sqrtf(parts[0] * parts[0] + parts[1] * parts[1] + parts[2] * parts[2]);
    if (length > 1e14f || length < 1e-12f)
        return vector;
    return _mm_mul_ps(vector, _mm_set1_ps(1.0f / length));
}

static void animate_vertex(const source_t *source, const matrix_t *bones, float *position, float *normal)
{
    const matrix_t *matrix = &bones[source->bone[0]];
    __m128 moved = _mm_add_ps(rotate(source->position, matrix), _mm_loadu_ps(matrix->row[3]));
    __m128 turned = rotate(source->normal, matrix);
    if (source->bones > 1) {
        __m128 weight = _mm_set1_ps(source->weights[0]);
        moved = _mm_mul_ps(moved, weight);
        turned = _mm_mul_ps(turned, weight);
        for (int i = 1; i < source->bones; i++) {
            matrix = &bones[source->bone[i]];
            weight = _mm_set1_ps(source->weights[i]);
            __m128 more = _mm_add_ps(rotate(source->position, matrix), _mm_loadu_ps(matrix->row[3]));
            moved = _mm_add_ps(moved, _mm_mul_ps(more, weight));
            turned = _mm_add_ps(turned, _mm_mul_ps(rotate(source->normal, matrix), weight));
        }
    }
    store(position, moved);
    store(normal, normalize(turned));
}

static vertex_t *lock_buffer(uint32_t buffer)
{
    uint32_t vertices = 0;
    uint32_t arguments[4] = {0, 0, guest_push(&vertices, sizeof vertices), 0};
    g_ecx = buffer;
    native32_call_guest(MEM32(MEM32(buffer) + METHOD_LOCK), 4, arguments);
    guest_pop(&vertices, sizeof vertices);
    return (vertex_t *)guest_pointer(vertices);
}

static void unlock_buffer(uint32_t buffer)
{
    g_ecx = buffer;
    native32_call_guest(MEM32(MEM32(buffer) + METHOD_UNLOCK), 0, NULL);
}

static void compare(const float *ours, const float *theirs)
{
    for (int i = 0; i < 3; i++) {
        float difference = fabsf(ours[i] - theirs[i]);
        checked++;
        if (!(difference <= TOLERANCE * (1.0f + fabsf(theirs[i]))))
            different++;
        else if (difference > largest)
            largest = difference;
    }
}

static void verify(uint32_t skin, uint32_t buffer, const matrix_t *bones)
{
    uint32_t count = MEM32(skin + engine_info.skin_vertices);
    const source_t *source = (const source_t *)guest_pointer(MEM32(skin + engine_info.skin_source));
    result_t *results = count == MEM32(buffer + engine_info.buffer_vertices) ? malloc(count * sizeof *results) : NULL;
    for (uint32_t i = 0; results && i < count; i++)
        animate_vertex(&source[i], bones, results[i].position, results[i].normal);
    lifted_animate();
    if (!results)
        return;
    uint32_t result = g_eax;
    const vertex_t *vertices = lock_buffer(buffer);
    for (uint32_t i = 0; vertices && i < count; i++) {
        compare(results[i].position, vertices[i].position);
        compare(results[i].normal, vertices[i].normal);
    }
    unlock_buffer(buffer);
    g_eax = result;
    free(results);
}

void hook_animate(void)
{
    uint32_t skin = g_ecx, buffer = MEM32(g_esp + 4);
    const matrix_t *bones = (const matrix_t *)guest_pointer(MEM32(g_esp + 8));
    uint32_t count = MEM32(skin + engine_info.skin_vertices);
    if (options.original) {
        lifted_animate();
        return;
    }
    if (options.verify) {
        verify(skin, buffer, bones);
        return;
    }
    g_eax = 0;
    if (count == MEM32(buffer + engine_info.buffer_vertices)) {
        const source_t *source = (const source_t *)guest_pointer(MEM32(skin + engine_info.skin_source));
        vertex_t *vertices = lock_buffer(buffer);
        for (uint32_t i = 0; i < count; i++)
            animate_vertex(&source[i], bones, vertices[i].position, vertices[i].normal);
        if (mood_wanted())
            snow_animated(vertices);
        if (tracks_wanted())
            tracks_animated(vertices);
        unlock_buffer(buffer);
        g_eax = 1;
    }
    g_esp += 4 + 3 * 4;
}

void hooks_report(void)
{
    hook_physics_report();
    hook_math_report();
    if (options.verify)
        log_line("animation: %u values compared, %u different, largest accepted difference %g", checked, different,
                 largest);
}
