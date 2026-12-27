#include "sharpen.h"

#include <string.h>

#if defined(_M_IX86) || defined(_M_X64) || defined(__i386__) || defined(__x86_64__)
#define HAS_SSE
#include <immintrin.h>
#endif
#ifdef _MSC_VER
#include <intrin.h>
#define WITH_AVX2
#elif defined(HAS_SSE)
#define WITH_AVX2 __attribute__((target("avx2,fma")))
#endif

#include "log.h"

#define LAYERS SHARPEN_LAYERS
#define CHANNELS SHARPEN_CHANNELS
#define COLORS 3
#define NEAR 9
#define BLOCK 16
#define LAST_CHANNELS (COLORS * SHARPEN_TIMES * SHARPEN_TIMES)
#define HALF_FLOATS 0x01306B47
#define CORE 128
#define WHOLE (CORE + 2 * LAYERS)
#define STRIDE (WHOLE * CHANNELS)
#define MOST_WORKERS 8
#define ALIGNMENT 32

typedef sharpen_layer_t layer_t;

typedef void (*row_t)(const layer_t *layer, int block, const float *const rows[3], int width, float *line);

typedef struct {
    const SDL_Surface *source;
    SDL_Surface *target;
    SDL_AtomicInt next, failed, *stop;
    int across, down;
} job_t;

static layer_t layers[LAYERS];
static row_t row;
static bool ready;

static float half_to_float(Uint16 half)
{
    int exponent = half >> 10 & 31, mantissa = half & 1023;
    float value = exponent ? SDL_scalbnf(1.0f + (float)mantissa / 1024.0f, exponent - 15) : SDL_scalbnf((float)mantissa / 1024.0f, -14);
    return half & 0x8000 ? -value : value;
}

static bool read_layer(layer_t *layer, int number, const Uint8 **at, size_t *left)
{
    Uint32 kind;
    layer->inputs = number ? CHANNELS : COLORS;
    layer->outputs = number == LAYERS - 1 ? LAST_CHANNELS : CHANNELS;
    size_t count = (size_t)layer->inputs * layer->outputs * NEAR, floats = (size_t)layer->outputs * sizeof(float);
    bool last = number == LAYERS - 1;
    size_t size = sizeof kind + count * 2 + floats * (last ? 1 : 2);
    if (*left < size)
        return false;
    memcpy(&kind, *at, sizeof kind);
    layer->weights = SDL_aligned_alloc(ALIGNMENT, count * sizeof(float));
    if (kind != HALF_FLOATS || !layer->weights)
        return false;
    const Uint8 *from = *at + sizeof kind;
    for (int out = 0; out < layer->outputs; out++)
        for (int in = 0; in < layer->inputs; in++)
            for (int near = 0; near < NEAR; near++, from += 2)
                layer->weights[((out / BLOCK * NEAR + near) * layer->inputs + in) * BLOCK + out % BLOCK] = half_to_float((Uint16)(from[0] | from[1] << 8));
    memcpy(layer->bias, from, floats);
    for (int i = 0; i < CHANNELS; i++)
        layer->slope[i] = 1.0f;
    if (!last)
        memcpy(layer->slope, from + floats, floats);
    *at += size;
    *left -= size;
    return true;
}

const sharpen_layer_t *sharpen_layer(int number)
{
    return &layers[number];
}

float sharpen_weight(const sharpen_layer_t *layer, int output, int near, int input)
{
    return layer->weights[((output / BLOCK * NEAR + near) * layer->inputs + input) * BLOCK + output % BLOCK];
}

#ifdef HAS_SSE
static void row_everywhere(const layer_t *layer, int block, const float *const rows[3], int width, float *line)
{
    const float *weights = layer->weights + (size_t)block * NEAR * layer->inputs * BLOCK, *bias = layer->bias + block * BLOCK, *slope = layer->slope + block * BLOCK;
    const __m128 zero = _mm_setzero_ps();
    for (int x = 0; x < width; x++) {
        const float *w = weights;
        __m128 sum[4];
        for (int i = 0; i < 4; i++)
            sum[i] = _mm_loadu_ps(bias + i * 4);
        for (int near = 0; near < NEAR; near++) {
            const float *in = rows[near / 3] + (x + near % 3) * CHANNELS;
            __m128 a = sum[0], b = sum[1], c = sum[2], d = sum[3];
            for (int i = 0; i < layer->inputs; i++, w += BLOCK) {
                __m128 value = _mm_set1_ps(in[i]);
                a = _mm_add_ps(a, _mm_mul_ps(value, _mm_load_ps(w)));
                b = _mm_add_ps(b, _mm_mul_ps(value, _mm_load_ps(w + 4)));
                c = _mm_add_ps(c, _mm_mul_ps(value, _mm_load_ps(w + 8)));
                d = _mm_add_ps(d, _mm_mul_ps(value, _mm_load_ps(w + 12)));
            }
            sum[0] = a;
            sum[1] = b;
            sum[2] = c;
            sum[3] = d;
        }
        for (int i = 0; i < 4; i++) {
            __m128 below = _mm_mul_ps(_mm_min_ps(sum[i], zero), _mm_loadu_ps(slope + i * 4));
            _mm_storeu_ps(line + (size_t)x * CHANNELS + block * BLOCK + i * 4, _mm_add_ps(_mm_max_ps(sum[i], zero), below));
        }
    }
}

WITH_AVX2 static void row_fast(const layer_t *layer, int block, const float *const rows[3], int width, float *line)
{
    const float *weights = layer->weights + (size_t)block * NEAR * layer->inputs * BLOCK, *bias = layer->bias + block * BLOCK, *slope = layer->slope + block * BLOCK;
    const int inputs = layer->inputs;
    int x = 0;
    for (; x + 3 <= width; x += 3) {
        const float *w = weights;
        __m256 a = _mm256_loadu_ps(bias), b = _mm256_loadu_ps(bias + 8), c = a, d = b, e = a, f = b;
        for (int near = 0; near < NEAR; near++) {
            const float *in = rows[near / 3] + (x + near % 3) * CHANNELS;
            for (int i = 0; i < inputs; i++, w += BLOCK) {
                __m256 value = _mm256_broadcast_ss(in + i);
                a = _mm256_fmadd_ps(value, _mm256_load_ps(w), a);
                b = _mm256_fmadd_ps(value, _mm256_load_ps(w + 8), b);
                value = _mm256_broadcast_ss(in + i + CHANNELS);
                c = _mm256_fmadd_ps(value, _mm256_load_ps(w), c);
                d = _mm256_fmadd_ps(value, _mm256_load_ps(w + 8), d);
                value = _mm256_broadcast_ss(in + i + CHANNELS * 2);
                e = _mm256_fmadd_ps(value, _mm256_load_ps(w), e);
                f = _mm256_fmadd_ps(value, _mm256_load_ps(w + 8), f);
            }
        }
        const __m256 sums[6] = {a, b, c, d, e, f}, zero = _mm256_setzero_ps();
        for (int i = 0; i < 6; i++) {
            __m256 below = _mm256_mul_ps(_mm256_min_ps(sums[i], zero), _mm256_loadu_ps(slope + i % 2 * 8));
            _mm256_storeu_ps(line + (size_t)(x + i / 2) * CHANNELS + block * BLOCK + i % 2 * 8, _mm256_add_ps(_mm256_max_ps(sums[i], zero), below));
        }
    }
    _mm256_zeroupper();
    if (x < width) {
        const float *const rest[3] = {rows[0] + x * CHANNELS, rows[1] + x * CHANNELS, rows[2] + x * CHANNELS};
        row_everywhere(layer, block, rest, width - x, line + (size_t)x * CHANNELS);
    }
}
#else
static void row_everywhere(const layer_t *layer, int block, const float *const rows[3], int width, float *line)
{
    const float *weights = layer->weights + (size_t)block * NEAR * layer->inputs * BLOCK, *bias = layer->bias + block * BLOCK, *slope = layer->slope + block * BLOCK;
    for (int x = 0; x < width; x++) {
        const float *w = weights;
        float sum[BLOCK], *to = line + (size_t)x * CHANNELS + block * BLOCK;
        memcpy(sum, bias, sizeof sum);
        for (int near = 0; near < NEAR; near++) {
            const float *in = rows[near / 3] + (x + near % 3) * CHANNELS;
            for (int i = 0; i < layer->inputs; i++, w += BLOCK)
                for (int out = 0; out < BLOCK; out++)
                    sum[out] += in[i] * w[out];
        }
        for (int out = 0; out < BLOCK; out++)
            to[out] = sum[out] > 0.0f ? sum[out] : sum[out] * slope[out];
    }
}
#endif

static row_t best_row(void)
{
#if defined(_MSC_VER)
    int features[4];
    __cpuid(features, 1);
    return SDL_HasAVX2() && features[2] & 1 << 12 ? row_fast : row_everywhere;
#elif defined(HAS_SSE)
    return __builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma") ? row_fast : row_everywhere;
#else
    return row_everywhere;
#endif
}

bool sharpen_start(const void *network, size_t size)
{
    const Uint8 *at = network;
    row = best_row();
    ready = true;
    for (int i = 0; i < LAYERS; i++)
        ready = ready && read_layer(&layers[i], i, &at, &size);
    if (!ready || size)
        log_line("the network that sharpens pictures is damaged");
    return ready;
}

static const Uint8 *pixel_of(const SDL_Surface *surface, int x, int y)
{
    x = SDL_clamp(x, 0, surface->w - 1);
    y = SDL_clamp(y, 0, surface->h - 1);
    return (const Uint8 *)surface->pixels + y * surface->pitch + x * 4;
}

static void write_tile(const job_t *job, const float *values, int left, int top)
{
    for (int y = 0; y < CORE && top + y < job->source->h; y++) {
        for (int x = 0; x < CORE && left + x < job->source->w; x++) {
            const float *value = values + (size_t)y * STRIDE + (size_t)x * CHANNELS;
            const Uint8 *before = pixel_of(job->source, left + x, top + y);
            for (int i = 0; i < SHARPEN_TIMES * SHARPEN_TIMES; i++) {
                Uint8 *pixel = (Uint8 *)job->target->pixels + ((top + y) * SHARPEN_TIMES + i / SHARPEN_TIMES) * job->target->pitch +
                               ((left + x) * SHARPEN_TIMES + i % SHARPEN_TIMES) * 4;
                for (int c = 0; c < COLORS; c++)
                    pixel[c] = (Uint8)SDL_clamp((value[c * SHARPEN_TIMES * SHARPEN_TIMES + i] + (float)before[c] / 255.0f) * 255.0f + 0.5f, 0.0f, 255.0f);
                pixel[3] = 255;
            }
        }
    }
}

static void run_tile(const job_t *job, float *values, float *line, int left, int top)
{
    for (int y = 0; y < WHOLE; y++) {
        for (int x = 0; x < WHOLE; x++) {
            const Uint8 *pixel = pixel_of(job->source, left + x - LAYERS, top + y - LAYERS);
            for (int c = 0; c < COLORS; c++)
                values[(size_t)y * STRIDE + (size_t)x * CHANNELS + c] = (float)pixel[c] / 255.0f;
        }
    }
    for (int i = 0; i < LAYERS; i++) {
        int size = WHOLE - 2 * (i + 1);
        for (int y = 0; y < size; y++) {
            float *start = values + (size_t)y * STRIDE;
            const float *const rows[3] = {start, start + STRIDE, start + 2 * STRIDE};
            for (int block = 0; block < layers[i].outputs / BLOCK; block++)
                row(&layers[i], block, rows, size, line);
            memcpy(start, line, (size_t)size * CHANNELS * sizeof(float));
        }
    }
    write_tile(job, values, left, top);
}

static int SDLCALL work_on(void *data)
{
    job_t *job = data;
    SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_LOW);
    float *values = SDL_aligned_alloc(ALIGNMENT, (size_t)WHOLE * STRIDE * sizeof(float)), *line = SDL_aligned_alloc(ALIGNMENT, STRIDE * sizeof(float));
    for (int i; values && line && (i = SDL_AddAtomicInt(&job->next, 1)) < job->across * job->down;) {
        if (SDL_GetAtomicInt(job->stop)) {
            SDL_SetAtomicInt(&job->failed, 1);
            break;
        }
        run_tile(job, values, line, i % job->across * CORE, i / job->across * CORE);
    }
    if (!values || !line)
        SDL_SetAtomicInt(&job->failed, 1);
    SDL_aligned_free(values);
    SDL_aligned_free(line);
    return 0;
}

SDL_Surface *sharpen(const SDL_Surface *picture, SDL_AtomicInt *stop)
{
    SDL_Thread *workers[MOST_WORKERS] = {0};
    job_t job = {.source = picture, .stop = stop, .across = (picture->w + CORE - 1) / CORE, .down = (picture->h + CORE - 1) / CORE};
    int count = SDL_clamp(SDL_GetNumLogicalCPUCores() - 2, 0, SDL_min(MOST_WORKERS, job.across * job.down - 1));
    if (!ready)
        return NULL;
    job.target = SDL_CreateSurface(picture->w * SHARPEN_TIMES, picture->h * SHARPEN_TIMES, SDL_PIXELFORMAT_ABGR8888);
    if (!job.target)
        return NULL;
    for (int i = 0; i < count; i++)
        workers[i] = SDL_CreateThread(work_on, "sharpen", &job);
    work_on(&job);
    for (int i = 0; i < count; i++)
        SDL_WaitThread(workers[i], NULL);
    if (SDL_GetAtomicInt(&job.failed)) {
        SDL_DestroySurface(job.target);
        return NULL;
    }
    return job.target;
}
