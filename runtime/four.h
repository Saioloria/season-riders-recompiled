#ifndef SR_FOUR_H
#define SR_FOUR_H

#if defined(_M_IX86) || defined(_M_X64) || defined(__i386__) || defined(__x86_64__)
#include <xmmintrin.h>
#else
#include <math.h>
#include <string.h>

typedef float __m128 __attribute__((vector_size(16)));
typedef float __m64 __attribute__((vector_size(8)));

static inline __m128 _mm_set1_ps(float value)
{
    return (__m128){value, value, value, value};
}

static inline __m128 _mm_loadu_ps(const float *from)
{
    __m128 value;
    memcpy(&value, from, sizeof value);
    return value;
}

static inline void _mm_storeu_ps(float *to, __m128 value)
{
    memcpy(to, &value, sizeof value);
}

static inline __m128 _mm_load_ss(const float *from)
{
    return (__m128){*from, 0.0f, 0.0f, 0.0f};
}

static inline void _mm_store_ss(float *to, __m128 value)
{
    *to = value[0];
}

static inline void _mm_storel_pi(__m64 *to, __m128 value)
{
    memcpy(to, &value, sizeof *to);
}

static inline float _mm_cvtss_f32(__m128 value)
{
    return value[0];
}

static inline __m128 _mm_movehl_ps(__m128 low, __m128 high)
{
    return (__m128){high[2], high[3], low[2], low[3]};
}

static inline __m128 _mm_add_ps(__m128 a, __m128 b)
{
    return a + b;
}

static inline __m128 _mm_mul_ps(__m128 a, __m128 b)
{
    return a * b;
}

static inline __m128 _mm_add_ss(__m128 a, __m128 b)
{
    a[0] += b[0];
    return a;
}

static inline __m128 _mm_sub_ss(__m128 a, __m128 b)
{
    a[0] -= b[0];
    return a;
}

static inline __m128 _mm_mul_ss(__m128 a, __m128 b)
{
    a[0] *= b[0];
    return a;
}

static inline __m128 _mm_sqrt_ss(__m128 a)
{
    a[0] = sqrtf(a[0]);
    return a;
}
#endif

#endif
