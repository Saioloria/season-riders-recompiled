#include "effects_inner.h"

#include <math.h>
#include <string.h>

#include "film.h"
#include "focus.h"
#include "log.h"

#pragma code_seg(".r9$m")

#define SIZE 1024
#define LASTS 250000000u
#define MOVED 1.0f
#define TURNED 0.9995f
#define SMALLEST 24.0f

ground_map_t effects_ground;
static SDL_GPUDevice *gpu;

bool ground_start(SDL_GPUDevice *device)
{
    gpu = device;
    return true;
}

static void look_ahead(float *ahead)
{
    const D3DMATRIX *view = &effects_scene.view;
    float length = sqrtf(view->m[0][2] * view->m[0][2] + view->m[2][2] * view->m[2][2]);
    ahead[0] = length > 0.0f ? view->m[0][2] / length : 0.0f;
    ahead[1] = length > 0.0f ? view->m[2][2] / length : 1.0f;
}

bool ground_needs_drawing(float reach)
{
    const ground_map_t *map = &effects_ground;
    float ahead[2], side = effects_scene.eye[0] - map->middle[0], along = effects_scene.eye[2] - map->middle[1];
    look_ahead(ahead);
    return !map->depth || map->reach != SDL_max(reach, SMALLEST) || film_nanoseconds() - map->drawn >= LASTS || side * side + along * along > MOVED * MOVED || ahead[0] * map->ahead[0] + ahead[1] * map->ahead[1] < TURNED;
}

float ground_seconds(void)
{
    static uint64_t last;
    static double seconds;
    uint64_t now = film_nanoseconds();
    if (last && now > last && now - last < SDL_NS_PER_SECOND && focus_shows_world())
        seconds += (double)(now - last) / (double)SDL_NS_PER_SECOND;
    last = now;
    seconds = fmod(seconds, 7200.0);
    return (float)seconds;
}

SDL_GPURenderPass *ground_begin(SDL_GPUCommandBuffer *commands, float reach, D3DMATRIX *space)
{
    ground_map_t *map = &effects_ground;
    const D3DMATRIX *view = &effects_scene.view;
    const float *eye = effects_scene.eye, cell = 2.0f * SDL_max(reach, SMALLEST) / SIZE;
    D3DMATRIX back = {0}, above = {0};
    if (!map->depth) {
        map->color = effects_map(gpu, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SIZE, SIZE, false);
        map->surface = effects_map(gpu, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SIZE, SIZE, false);
        map->depth = effects_map(gpu, SDL_GPU_TEXTUREFORMAT_D32_FLOAT, SIZE, SIZE, true);
    }
    if (!map->color || !map->surface || !map->depth) {
        log_line("effects: no room for the map of the ground: %s", SDL_GetError());
        return NULL;
    }
    const SDL_GPULoadOp begin = map->frame == effects_scene.frame ? SDL_GPU_LOADOP_LOAD : SDL_GPU_LOADOP_CLEAR;
    reach = SDL_max(reach, SMALLEST);
    map->reach = reach;
    map->height = eye[1];
    map->frame = effects_scene.frame;
    map->drawn = film_nanoseconds();
    look_ahead(map->ahead);
    map->middle[0] = floorf(eye[0] / cell) * cell;
    map->middle[1] = floorf(eye[2] / cell) * cell;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++)
            back.m[i][j] = view->m[j][i];
        back.m[3][i] = eye[i];
    }
    back.m[3][3] = above.m[3][3] = 1.0f;
    above.m[0][0] = above.m[2][1] = 1.0f / reach;
    above.m[1][2] = -1.0f / (2.0f * GROUND_DEEP);
    above.m[3][0] = -map->middle[0] / reach;
    above.m[3][1] = -map->middle[1] / reach;
    above.m[3][2] = eye[1] / (2.0f * GROUND_DEEP) + 0.5f;
    map->space = above;
    *space = effects_times(&back, &above);
    const SDL_GPUColorTargetInfo colors[] = {{.texture = map->color, .load_op = begin, .store_op = SDL_GPU_STOREOP_STORE}, {.texture = map->surface, .load_op = begin, .store_op = SDL_GPU_STOREOP_STORE}};
    return SDL_BeginGPURenderPass(commands, colors, 2, &(SDL_GPUDepthStencilTargetInfo){.texture = map->depth, .clear_depth = 1.0f, .load_op = begin, .store_op = SDL_GPU_STOREOP_STORE,
                                  .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE, .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE});
}
