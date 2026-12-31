#include <float.h>
#include <math.h>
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
#define SORTED 8192
#define SORTED_ROWS 6
#define SHOWN 5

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

static void differs(const char *what, int place, float ours, float theirs)
{
    if (different++ < SHOWN)
        log_line("matrices: %s, value %d is %.9g instead of %.9g", what, place, ours, theirs);
}

static bool too_small(float ours, float theirs)
{
    return fabsf(ours) < FLT_MIN && fabsf(theirs) < FLT_MIN;
}

static void compare(const char *what, const float *ours, const float *theirs, int count)
{
    for (int i = 0; i < count; i++) {
        compared++;
        if (memcmp(&ours[i], &theirs[i], sizeof *ours) && (ours[i] == ours[i] || theirs[i] == theirs[i]) && !too_small(ours[i], theirs[i]))
            differs(what, i, ours[i], theirs[i]);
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
        compare("multiply", ours, floats(result), 16);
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
        compare("transform", ours, floats(result), 3);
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
        compare("distance", &ours, &theirs, 1);
        return;
    }
    X87_PUSH((double)ours);
    g_esp += 4;
}

typedef struct {
    float key;
    uint32_t item;
} sorted_t;

static struct {
    uint32_t head, count;
    bool falling;
    sorted_t items[SORTED];
} rows[SORTED_ROWS];

static bool comes_before(float key, float other, bool falling)
{
    return falling ? key > other : key < other;
}

static void read_row(int row, uint32_t head, bool falling)
{
    rows[row].head = head;
    rows[row].falling = falling;
    rows[row].count = 0;
    for (uint32_t at = MEM32(head); at; at = MEM32(at + SORT_NEXT)) {
        if (rows[row].count < SORTED)
            rows[row].items[rows[row].count] = (sorted_t){MEMF(at + SORT_KEY), at};
        rows[row].count++;
    }
}

static bool is_place(int row, uint32_t place, float key)
{
    const sorted_t *items = rows[row].items;
    uint32_t count = rows[row].count, before = place ? items[place - 1].item : 0, at = place < count ? items[place].item : 0;
    bool falling = rows[row].falling;
    return MEM32(before ? before + SORT_NEXT : rows[row].head) == at && (!before || !comes_before(key, MEMF(before + SORT_KEY), falling)) && (!at || comes_before(key, MEMF(at + SORT_KEY), falling)) &&
           MEM32(rows[row].head) == items[0].item && !MEM32(items[count - 1].item + SORT_NEXT);
}

static uint32_t find_place(int row, float key)
{
    uint32_t low = 0, high = rows[row].count;
    while (low < high) {
        uint32_t middle = (low + high) / 2;
        if (comes_before(key, rows[row].items[middle].key, rows[row].falling))
            high = middle;
        else
            low = middle + 1;
    }
    return low;
}

static bool insert_quickly(uint32_t head, uint32_t item, float key, bool falling, uint32_t *before, uint32_t *at)
{
    static int next;
    int row = 0;
    while (row < SORTED_ROWS && (rows[row].head != head || rows[row].falling != falling))
        row++;
    if (row == SORTED_ROWS) {
        row = next;
        next = (next + 1) % SORTED_ROWS;
        rows[row].count = 0;
    }
    if (key != key)
        return false;
    uint32_t place = rows[row].count && rows[row].count < SORTED ? find_place(row, key) : 0;
    if (!MEM32(head)) {
        read_row(row, head, falling);
        place = 0;
    } else if (!rows[row].count || rows[row].count >= SORTED || !is_place(row, place, key)) {
        read_row(row, head, falling);
        if (rows[row].count >= SORTED)
            return false;
        place = find_place(row, key);
        if (!is_place(row, place, key)) {
            rows[row].count = 0;
            return false;
        }
    }
    sorted_t *items = rows[row].items;
    *before = place ? items[place - 1].item : 0;
    *at = place < rows[row].count ? items[place].item : 0;
    memmove(items + place + 1, items + place, (rows[row].count - place) * sizeof *items);
    items[place] = (sorted_t){key, item};
    rows[row].count++;
    return true;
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
    if (!insert_quickly(head, item, key, falling, &before, &at)) {
        before = 0;
        at = MEM32(head);
        while (at && !(falling ? key > MEMF(at + SORT_KEY) : key < MEMF(at + SORT_KEY))) {
            before = at;
            at = MEM32(at + SORT_NEXT);
        }
    }
    if (options.verify) {
        lifted_insert_sorted();
        compared++;
        if (MEM32(before ? before + SORT_NEXT : head) != item || (at && MEM32(item + SORT_NEXT) != at))
            differs("sorting", 0, key, before ? MEMF(before + SORT_KEY) : 0.0f);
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
