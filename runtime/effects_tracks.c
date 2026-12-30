#include "effects_tracks.h"
#include "effects_inner.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "effects_puffs.h"
#include "film.h"
#include "log.h"
#include "options.h"
#include "packs.h"

#pragma code_seg(".r9$m")

#define CELLS 1024
#define CELL 0.03f
#define WIDE (CELLS * CELL)
#define PLACES 160
#define PLACE_SIZE 0.5f
#define NOWHERE -1e9f
#define MOVE 4.0f
#define LEVEL 128
#define FIGURES 128
#define KNOWN 512
#define TOUCH 0.035f
#define PLANTED 1.1f
#define FEET 8
#define ONE_FOOT 0.20f
#define SAME_PLACE 0.08f
#define NEXT_PRINT 0.22f
#define STANDS 30
#define PRINTS 16
#define FLAT 0.38f
#define STAYS 15000
#define BANDS 32
#define BAND (CELLS / BANDS)
#define CLOSES 12000
#define TILE 64
#define TILES 6144
#define OFTEN 12000000u

typedef struct {
    float x, z;
    DWORD since, at;
    bool stamped;
} print_t;

typedef struct {
    const void *vertices;
    float (*now)[2], (*before)[2];
    uint32_t count;
    uint64_t at, step;
    float middle[3], heading[2];
    print_t prints[PRINTS];
    int next_print;
    unsigned frame, used;
    bool placed, fresh;
} figure_t;

typedef struct {
    int column, row;
    uint8_t (*cells)[2];
} tile_t;

static uint8_t cells[CELLS][CELLS][2];
static uint16_t born[CELLS][CELLS];
static float heights[PLACES][PLACES];
static figure_t figures[FIGURES];
static uint32_t known[KNOWN];
static int figure_count, known_count, tile_count, next_tile;
static tile_t tiles[TILES];
static float middle_x, middle_z;
static unsigned frames;
static bool started;
static tracks_t wanted;
static int dirty_from = CELLS, dirty_to;
static SDL_GPUDevice *gpu;
static SDL_GPUTexture *map;
static SDL_GPUTransferBuffer *buffer;

bool tracks_wanted(void)
{
    return wanted != TRACKS_OFF;
}

bool tracks_follow(void)
{
    return wanted || puffs_wanted();
}

void tracks_use(tracks_t how)
{
    if (!how && (wanted || !puffs_wanted()))
        started = false;
    wanted = how;
}

static uint16_t clock_now(void)
{
    return (uint16_t)(film_ticks() / 250);
}

static void mark_dirty(int row)
{
    dirty_from = SDL_min(dirty_from, row);
    dirty_to = SDL_max(dirty_to, row + 1);
}

static figure_t *find_figure(const void *vertices)
{
    for (int i = 0; i < figure_count; i++)
        if (figures[i].vertices == vertices)
            return &figures[i];
    return NULL;
}

void tracks_animated(const void *vertices)
{
    figure_t *figure = find_figure(vertices);
    if (!figure && figure_count < FIGURES) {
        figure = &figures[figure_count++];
        figure->vertices = vertices;
    }
    uint64_t now = film_nanoseconds();
    if (!figure || (figure->at && (figure->frame == frames || now - figure->at < OFTEN)))
        return;
    figure->fresh = true;
    figure->used = 0;
    figure->frame = frames;
    float(*old)[2] = figure->before;
    figure->before = figure->now;
    figure->now = old;
    figure->step = now - figure->at;
    figure->at = now;
}

static bool make_room(figure_t *figure, uint32_t count)
{
    if (count <= figure->count)
        return true;
    float(*now)[2] = calloc(count, sizeof *now), (*before)[2] = calloc(count, sizeof *before);
    if (!now || !before) {
        free(now);
        free(before);
        return false;
    }
    free(figure->now);
    free(figure->before);
    figure->now = now;
    figure->before = before;
    figure->count = count;
    return true;
}

static bool is_planted(const figure_t *figure, uint32_t corner, const float *place)
{
    float x = place[0] - figure->before[corner][0], z = place[2] - figure->before[corner][1], most = PLANTED * (float)figure->step / 1e9f;
    figure->now[corner][0] = place[0];
    figure->now[corner][1] = place[2];
    return x * x + z * z < most * most;
}

static int wrapped(int cell)
{
    return cell & (CELLS - 1);
}

static float *height_at(float x, float z)
{
    int column = (int)floorf((x - middle_x) / PLACE_SIZE) + PLACES / 2, row = (int)floorf((z - middle_z) / PLACE_SIZE) + PLACES / 2;
    return column < 0 || row < 0 || column >= PLACES || row >= PLACES ? NULL : &heights[row][column];
}

static tile_t *find_tile(int column, int row)
{
    for (int i = 0; i < tile_count; i++)
        if (tiles[i].column == column && tiles[i].row == row)
            return &tiles[i];
    return NULL;
}

static void keep_tile(int column, int row)
{
    bool pressed = false;
    for (int j = 0; j < TILE && !pressed; j++)
        for (int i = 0; i < TILE && !pressed; i++) {
            const uint8_t *cell = cells[wrapped(row * TILE + j)][wrapped(column * TILE + i)];
            pressed = cell[0] != LEVEL || cell[1];
        }
    if (!pressed)
        return;
    tile_t *tile = find_tile(column, row);
    if (!tile) {
        tile = &tiles[tile_count < TILES ? tile_count++ : next_tile++ % TILES];
        tile->column = column;
        tile->row = row;
    }
    if (!tile->cells && !(tile->cells = malloc(TILE * TILE * sizeof *tile->cells)))
        return;
    for (int j = 0; j < TILE; j++)
        for (int i = 0; i < TILE; i++)
            memcpy(tile->cells[j * TILE + i], cells[wrapped(row * TILE + j)][wrapped(column * TILE + i)], 2);
}

static void open_tile(int column, int row)
{
    const tile_t *tile = wanted == TRACKS_STAY ? find_tile(column, row) : NULL;
    for (int j = 0; j < TILE; j++) {
        int line = wrapped(row * TILE + j);
        for (int i = 0; i < TILE; i++) {
            uint8_t *cell = cells[line][wrapped(column * TILE + i)];
            cell[0] = tile && tile->cells ? tile->cells[j * TILE + i][0] : LEVEL;
            cell[1] = tile && tile->cells ? tile->cells[j * TILE + i][1] : 0;
        }
        mark_dirty(line);
    }
}

static void move_window(const float *eye)
{
    const int across = CELLS / TILE;
    static int left, top;
    int new_left = (int)floorf(eye[0] / CELL / TILE) - across / 2, new_top = (int)floorf(eye[2] / CELL / TILE) - across / 2;
    for (int row = new_top; row < new_top + across; row++)
        for (int column = new_left; column < new_left + across; column++) {
            if (started && column >= left && column < left + across && row >= top && row < top + across)
                continue;
            int old_column = left + ((column - left) % across + across) % across, old_row = top + ((row - top) % across + across) % across;
            if (started && wanted == TRACKS_STAY)
                keep_tile(old_column, old_row);
            open_tile(column, row);
        }
    left = new_left;
    top = new_top;
}

static void close_slowly(void)
{
    static DWORD last[BANDS];
    static int turn;
    DWORD now = film_ticks(), passed = now - last[turn];
    uint16_t clock = clock_now();
    int step = (int)SDL_min(passed * LEVEL / CLOSES + 1, LEVEL);
    last[turn] = now;
    for (int row = turn * BAND; row < (turn + 1) * BAND && wanted == TRACKS_FADE; row++) {
        bool any = false;
        for (int column = 0; column < CELLS; column++) {
            uint8_t *cell = cells[row][column];
            if ((cell[0] == LEVEL && !cell[1]) || (uint16_t)(clock - born[row][column]) < STAYS / 250)
                continue;
            cell[0] = (uint8_t)(cell[0] < LEVEL ? SDL_min(cell[0] + step, LEVEL) : SDL_max(cell[0] - step, LEVEL));
            cell[1] = (uint8_t)SDL_max(cell[1] - step * 2, 0);
            any = true;
        }
        if (any)
            mark_dirty(row);
    }
    turn = (turn + 1) % BANDS;
}

void tracks_frame(const float *eye)
{
    if (!tracks_follow())
        return;
    frames++;
    if (!started || fabsf(eye[0] - middle_x) > MOVE || fabsf(eye[2] - middle_z) > MOVE) {
        move_window(eye);
        middle_x = floorf(eye[0]);
        middle_z = floorf(eye[2]);
        for (int i = 0; i < PLACES * PLACES; i++)
            heights[0][i] = NOWHERE;
        known_count = 0;
        started = true;
    }
    static uint64_t closed;
    uint64_t now = film_nanoseconds();
    if (now - closed < OFTEN)
        return;
    closed = now;
    close_slowly();
}

static void in_world(const float *world, const float *place, float *result)
{
    for (int i = 0; i < 3; i++)
        result[i] = place[0] * world[i] + place[1] * world[4 + i] + place[2] * world[8 + i] + world[12 + i];
}

static void triangle(const float *a, const float *b, const float *c)
{
    float area = (b[0] - a[0]) * (c[2] - a[2]) - (c[0] - a[0]) * (b[2] - a[2]);
    if (fabsf(area) < 1e-6f)
        return;
    const float edge = PLACES * PLACE_SIZE / 2.0f;
    float left = SDL_max(SDL_min(SDL_min(a[0], b[0]), c[0]), middle_x - edge), right = SDL_min(SDL_max(SDL_max(a[0], b[0]), c[0]), middle_x + edge);
    float top = SDL_max(SDL_min(SDL_min(a[2], b[2]), c[2]), middle_z - edge), bottom = SDL_min(SDL_max(SDL_max(a[2], b[2]), c[2]), middle_z + edge);
    for (float z = floorf(top / PLACE_SIZE) * PLACE_SIZE; z <= bottom; z += PLACE_SIZE)
        for (float x = floorf(left / PLACE_SIZE) * PLACE_SIZE; x <= right; x += PLACE_SIZE) {
            float second = ((x - a[0]) * (c[2] - a[2]) - (c[0] - a[0]) * (z - a[2])) / area, third = ((b[0] - a[0]) * (z - a[2]) - (x - a[0]) * (b[2] - a[2])) / area;
            float *height = height_at(x + 0.01f, z + 0.01f);
            if (second >= -0.01f && third >= -0.01f && second + third <= 1.01f && height)
                *height = SDL_max(*height, a[1] + second * (b[1] - a[1]) + third * (c[1] - a[1]));
        }
}

void tracks_ground(const mesh_t *mesh)
{
    uint32_t mark = (uint32_t)(uintptr_t)mesh->vertices * 31u ^ mesh->first * 7u ^ (uint32_t)mesh->base * 13u ^ mesh->count;
    if (!started)
        return;
    for (int i = 0; i < known_count; i++)
        if (known[i] == mark)
            return;
    if (known_count < KNOWN)
        known[known_count++] = mark;
    for (uint32_t i = 0; i + 2 < mesh->count; i += mesh->strip ? 1 : 3) {
        float corners[3][3];
        for (uint32_t k = 0; k < 3; k++) {
            uint32_t number = mesh->indices ? (uint32_t)(mesh->indices[mesh->first + i + k] + mesh->base) : mesh->first + i + k;
            in_world(mesh->world, (const float *)(mesh->vertices + number * mesh->stride), corners[k]);
        }
        triangle(corners[0], corners[1], corners[2]);
    }
}

static float ground_below(float x, float z)
{
    float column = floorf(x / PLACE_SIZE) * PLACE_SIZE, row = floorf(z / PLACE_SIZE) * PLACE_SIZE, right = (x - column) / PLACE_SIZE, down = (z - row) / PLACE_SIZE, all[4];
    for (int i = 0; i < 4; i++) {
        const float *height = height_at(column + (float)(i % 2) * PLACE_SIZE + 0.01f, row + (float)(i / 2) * PLACE_SIZE + 0.01f);
        if (!height || *height == NOWHERE)
            return NOWHERE;
        all[i] = *height;
    }
    return (all[0] * (1.0f - right) + all[1] * right) * (1.0f - down) + (all[2] * (1.0f - right) + all[3] * right) * down;
}

static void flatten(float x, float z, float radius)
{
    int column = (int)floorf(x / CELL), row = (int)floorf(z / CELL), wide = (int)(radius / CELL);
    uint16_t now = clock_now();
    for (int j = -wide; j <= wide; j++) {
        int line = wrapped(row + j);
        for (int i = -wide; i <= wide; i++) {
            float away = sqrtf((float)(i * i + j * j)) / (float)wide;
            if (away >= 1.0f)
                continue;
            uint8_t *cell = cells[line][wrapped(column + i)], value = (uint8_t)(255.0f * SDL_min((1.0f - away) * 2.2f, 1.0f));
            if (value >= cell[1]) {
                cell[1] = value;
                born[line][wrapped(column + i)] = now;
            }
        }
        mark_dirty(line);
    }
}

static float hoof(float side, float ahead)
{
    float away = sqrtf(side * side + ahead * ahead) / 0.065f;
    if (away > 1.35f)
        return 0.0f;
    if (away > 1.0f)
        return -0.32f * (1.35f - away) / 0.35f;
    bool open = ahead < -0.012f && fabsf(side) < 0.026f;
    return open ? 0.45f : away > 0.52f ? 1.0f : 0.55f;
}

static float shoe(float side, float ahead)
{
    float wide = ahead > 0.01f ? 0.047f : 0.036f, away = sqrtf(side * side / (wide * wide) + ahead * ahead / (0.135f * 0.135f));
    if (away > 1.4f)
        return 0.0f;
    if (away > 1.0f)
        return -0.28f * (1.4f - away) / 0.4f;
    return fabsf(ahead + 0.035f) < 0.018f ? 0.5f : 0.85f;
}

static void stamp(float x, float z, const float *heading, bool horse)
{
    int column = (int)floorf(x / CELL), row = (int)floorf(z / CELL);
    uint16_t now = clock_now();
    for (int j = -7; j <= 7; j++) {
        int line = wrapped(row + j);
        for (int i = -7; i <= 7; i++) {
            float off_x = ((float)(column + i) + 0.5f) * CELL - x, off_z = ((float)(row + j) + 0.5f) * CELL - z;
            float ahead = off_x * heading[0] + off_z * heading[1], side = off_x * heading[1] - off_z * heading[0], depth = horse ? hoof(side, ahead) : shoe(side, ahead);
            uint8_t *cell = cells[line][wrapped(column + i)];
            int value = LEVEL - (int)(depth * (depth > 0.0f ? (float)LEVEL : 127.0f));
            if (depth == 0.0f || (depth < 0.0f && cell[0] < LEVEL))
                continue;
            cell[0] = (uint8_t)(depth > 0.0f ? SDL_min(value, cell[0]) : SDL_max(value, cell[0]));
            born[line][wrapped(column + i)] = now;
        }
        mark_dirty(line);
    }
}

static bool leaves_print(figure_t *figure, float x, float z)
{
    DWORD now = film_ticks();
    print_t *here = NULL;
    for (int i = 0; i < PRINTS; i++) {
        print_t *print = &figure->prints[i];
        float away = hypotf(print->x - x, print->z - z);
        if (!print->at || now - print->at > 2500)
            continue;
        if (print->stamped && away < NEXT_PRINT) {
            print->at = now;
            return false;
        }
        if (away < SAME_PLACE && now - print->at < 200)
            here = print;
    }
    if (!here) {
        here = &figure->prints[figure->next_print];
        figure->next_print = (figure->next_print + 1) % PRINTS;
        *here = (print_t){x, z, now, now, false};
    }
    here->at = now;
    here->stamped = now - here->since >= STANDS;
    return here->stamped;
}

void tracks_figure(const mesh_t *mesh, uint32_t lowest, uint32_t vertices, int kind)
{
    figure_t *figure = find_figure(mesh->vertices);
    if (!figure || !figure->fresh)
        return;
    if (figure->used && figure->used != frames) {
        figure->fresh = false;
        return;
    }
    figure->used = frames;
    if (!started || !make_room(figure, (uint32_t)((int32_t)(lowest + vertices) + mesh->base)))
        return;
    struct {
        float x, z;
        int count, planted;
    } feet[FEET];
    static DWORD told;
    float middle[3] = {0};
    int foot_count = 0, seen = 0;
    for (uint32_t i = lowest; i < lowest + vertices; i++) {
        float place[3];
        in_world(mesh->world, (const float *)(mesh->vertices + ((int32_t)i + mesh->base) * (int32_t)mesh->stride), place);
        if (fabsf(place[0] - middle_x) > WIDE / 2.0f - MOVE - 2.0f || fabsf(place[2] - middle_z) > WIDE / 2.0f - MOVE - 2.0f)
            continue;
        for (int k = 0; k < 3; k++)
            middle[k] += place[k];
        seen++;
        bool planted = is_planted(figure, (uint32_t)((int32_t)i + mesh->base), place);
        float ground = ground_below(place[0], place[2]), above = place[1] - ground;
        if (ground == NOWHERE || above > TOUCH || above < -0.4f)
            continue;
        int foot = 0;
        while (foot < foot_count && hypotf(feet[foot].x / (float)feet[foot].count - place[0], feet[foot].z / (float)feet[foot].count - place[2]) > ONE_FOOT)
            foot++;
        if (foot == FEET)
            continue;
        if (foot == foot_count)
            memset(&feet[foot_count++], 0, sizeof feet[0]);
        feet[foot].x += place[0];
        feet[foot].z += place[2];
        feet[foot].count++;
        feet[foot].planted += planted;
    }
    float side = middle[0] / (float)SDL_max(seen, 1) - figure->middle[0], along = middle[2] / (float)SDL_max(seen, 1) - figure->middle[2], length = hypotf(side, along);
    if (figure->placed && seen && length > 0.004f && length < 2.0f) {
        figure->heading[0] = side / length;
        figure->heading[1] = along / length;
    } else if (!figure->heading[0] && !figure->heading[1]) {
        figure->heading[1] = 1.0f;
    }
    for (int k = 0; k < 3; k++)
        figure->middle[k] = middle[k] / (float)SDL_max(seen, 1);
    figure->placed = seen > 0;
    int printed = 0;
    float passed = (float)figure->step / 1e9f, way[3] = {0};
    if (length < 2.0f && passed > 0.0f && passed < 0.5f && figure->placed) {
        way[0] = side / passed;
        way[2] = along / passed;
    }
    if (seen)
        puffs_breathe(mesh, lowest, vertices, kind, figure->middle, way, SDL_min(passed, 0.1f));
    for (int i = 0; i < foot_count; i++) {
        float x = feet[i].x / (float)feet[i].count, z = feet[i].z / (float)feet[i].count;
        if (wanted)
            flatten(x, z, kind == KIND_HORSE ? FLAT : FLAT * 0.6f);
        if (feet[i].planted * 2 < feet[i].count || !leaves_print(figure, x, z))
            continue;
        if (kind == KIND_HORSE)
            puffs_hoof((const float[3]){x, ground_below(x, z), z}, way);
        if (!wanted)
            continue;
        stamp(x, z, figure->heading, kind == KIND_HORSE);
        printed++;
    }
    if (options.seconds && printed && film_ticks() - told > 1000) {
        told = film_ticks();
        log_line("tracks: a %s of %u corners stands on %d feet at %.2f %.2f", kind == KIND_HORSE ? "horse" : "figure", (unsigned)vertices, foot_count, middle[0] / (float)seen, middle[2] / (float)seen);
    }
}

bool tracks_start(SDL_GPUDevice *device)
{
    gpu = device;
    map = SDL_CreateGPUTexture(gpu, &(SDL_GPUTextureCreateInfo){.type = SDL_GPU_TEXTURETYPE_2D, .format = SDL_GPU_TEXTUREFORMAT_R8G8_UNORM, .width = CELLS, .height = CELLS, .layer_count_or_depth = 1, .num_levels = 1,
                               .usage = SDL_GPU_TEXTUREUSAGE_SAMPLER});
    buffer = SDL_CreateGPUTransferBuffer(gpu, &(SDL_GPUTransferBufferCreateInfo){.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = sizeof cells});
    return map && buffer;
}

SDL_GPUTexture *tracks_map(SDL_GPUCommandBuffer *commands, float *place)
{
    place[0] = middle_x;
    place[1] = middle_z;
    place[2] = WIDE;
    place[3] = started ? 1.0f : 0.0f;
    static uint64_t loaded;
    uint64_t now = film_nanoseconds();
    if (dirty_from >= dirty_to || now - loaded < OFTEN)
        return map;
    loaded = now;
    size_t line = sizeof cells[0], size = (size_t)(dirty_to - dirty_from) * line;
    uint8_t *mapped = SDL_MapGPUTransferBuffer(gpu, buffer, true);
    if (!mapped)
        return map;
    memcpy(mapped, cells[dirty_from], size);
    SDL_UnmapGPUTransferBuffer(gpu, buffer);
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(commands);
    SDL_UploadToGPUTexture(copy, &(SDL_GPUTextureTransferInfo){.transfer_buffer = buffer}, &(SDL_GPUTextureRegion){.texture = map, .y = (Uint32)dirty_from, .w = CELLS, .h = (Uint32)(dirty_to - dirty_from), .d = 1}, false);
    SDL_EndGPUCopyPass(copy);
    dirty_from = CELLS;
    dirty_to = 0;
    return map;
}
