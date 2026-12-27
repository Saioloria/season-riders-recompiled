#include <stdbool.h>
#include <string.h>

#include "four.h"
#include "hooks.h"
#include "guest.h"
#include "log.h"
#include "native32.h"
#include "options.h"

#define DOUBLE_PRECISION 0x300
#define SORT_KEY 0x44
#define SORT_NEXT 0x48

static unsigned compared, different;

static const float *floats(uint32_t address)
{
    return (const float *)guest_pointer(address);
}

static bool as_in_the_game(void)
{
    return options.original || g_fpu_cw & DOUBLE_PRECISION;
}

static __m128 row_times(const float *row, const __m128 *matrix)
{
    __m128 sum = _mm_add_ps(_mm_mul_ps(matrix[2], _mm_set1_ps(row[2])), _mm_mul_ps(_mm_set1_ps(row[0]), matrix[0]));
    sum = _mm_add_ps(sum, _mm_mul_ps(_mm_set1_ps(row[3]), matrix[3]));
    return _mm_add_ps(sum, _mm_mul_ps(_mm_set1_ps(row[1]), matrix[1]));
}

static void multiply(float *result, const float *left, const float *right)
{
    float product[16];
    const __m128 matrix[4] = {_mm_loadu_ps(right), _mm_loadu_ps(right + 4), _mm_loadu_ps(right + 8), _mm_loadu_ps(right + 12)};
    for (int i = 0; i < 4; i++) {
        const float *row = left + i * 4;
        __m128 last = _mm_add_ss(_mm_mul_ss(_mm_load_ss(right + 15), _mm_load_ss(row + 3)), _mm_mul_ss(_mm_load_ss(right + 7), _mm_load_ss(row + 1)));
        last = _mm_add_ss(last, _mm_mul_ss(_mm_load_ss(right + 3), _mm_load_ss(row)));
        last = _mm_add_ss(last, _mm_mul_ss(_mm_load_ss(row + 2), _mm_load_ss(right + 11)));
        _mm_storeu_ps(product + i * 4, row_times(row, matrix));
        _mm_store_ss(product + i * 4 + 3, last);
    }
    memcpy(result, product, sizeof product);
}

static void transform(float *result, const float *point, const float *matrix)
{
    __m128 sum = _mm_mul_ps(_mm_set1_ps(point[2]), _mm_loadu_ps(matrix + 8));
    sum = _mm_add_ps(sum, _mm_mul_ps(_mm_set1_ps(point[1]), _mm_loadu_ps(matrix + 4)));
    sum = _mm_add_ps(sum, _mm_mul_ps(_mm_set1_ps(point[0]), _mm_loadu_ps(matrix)));
    sum = _mm_add_ps(sum, _mm_loadu_ps(matrix + 12));
    _mm_storel_pi((__m64 *)result, sum);
    _mm_store_ss(result + 2, _mm_movehl_ps(sum, sum));
}

static float distance(const float *from, const float *to)
{
    __m128 part[3], sum;
    for (int i = 0; i < 3; i++) {
        part[i] = _mm_sub_ss(_mm_load_ss(to + i), _mm_load_ss(from + i));
        part[i] = _mm_mul_ss(part[i], part[i]);
    }
    sum = _mm_add_ss(_mm_add_ss(part[2], part[1]), part[0]);
    return _mm_cvtss_f32(_mm_sqrt_ss(sum));
}

static void compare(const float *ours, const float *theirs, int count)
{
    for (int i = 0; i < count; i++) {
        compared++;
        if (memcmp(&ours[i], &theirs[i], sizeof *ours) && (ours[i] == ours[i] || theirs[i] == theirs[i]))
            different++;
    }
}

void hook_multiply(void)
{
    uint32_t result = MEM32(g_esp + 4);
    float ours[16];
    if (as_in_the_game()) {
        lifted_multiply();
        return;
    }
    multiply(options.verify ? ours : (float *)guest_pointer(result), floats(MEM32(g_esp + 8)), floats(MEM32(g_esp + 12)));
    if (options.verify) {
        lifted_multiply();
        compare(ours, floats(result), 16);
        return;
    }
    g_eax = result;
    g_esp += 4;
}

void hook_transform(void)
{
    uint32_t result = MEM32(g_esp + 4);
    float ours[3];
    if (as_in_the_game()) {
        lifted_transform();
        return;
    }
    transform(options.verify ? ours : (float *)guest_pointer(result), floats(MEM32(g_esp + 8)), floats(MEM32(g_esp + 12)));
    if (options.verify) {
        lifted_transform();
        compare(ours, floats(result), 3);
        return;
    }
    g_eax = result;
    g_esp += 4;
}

void hook_distance(void)
{
    if (as_in_the_game()) {
        lifted_distance();
        return;
    }
    float ours = distance(floats(MEM32(g_esp + 4)), floats(MEM32(g_esp + 8)));
    if (options.verify) {
        lifted_distance();
        float theirs = (float)X87_ST[0];
        compare(&ours, &theirs, 1);
        return;
    }
    X87_PUSH((double)ours);
    g_esp += 4;
}

void hook_insert_sorted(void)
{
    uint32_t item = MEM32(g_esp + 4), head = MEM32(g_esp + 8), before = 0, at = MEM32(head);
    bool falling = MEM32(g_esp + 12) == 1, first = !MEM32(g_esp + 12);
    float key = MEMF(item + SORT_KEY);
    if (options.original || (at && first)) {
        lifted_insert_sorted();
        return;
    }
    while (at && !(falling ? key > MEMF(at + SORT_KEY) : key < MEMF(at + SORT_KEY))) {
        before = at;
        at = MEM32(at + SORT_NEXT);
    }
    if (options.verify) {
        lifted_insert_sorted();
        compared++;
        different += MEM32(before ? before + SORT_NEXT : head) != item || (at && MEM32(item + SORT_NEXT) != at);
        return;
    }
    if (before)
        MEM32(before + SORT_NEXT) = item;
    else
        MEM32(head) = item;
    if (at)
        MEM32(item + SORT_NEXT) = at;
    g_eax = 1;
    g_esp += 4 + 3 * 4;
}

void hook_math_report(void)
{
    if (options.verify)
        log_line("matrices: %u values compared, %u different", compared, different);
}
