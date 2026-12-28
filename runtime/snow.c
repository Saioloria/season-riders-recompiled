#include "snow.h"

#include <math.h>
#include <string.h>
#include <windows.h>

#include "film.h"
#include "log.h"
#include "options.h"
#include "render9.h"
#include "settings.h"

#define CELL (SNOW_SIZE / SNOW_CELLS)
#define PLACES 192
#define PLACE_SIZE 0.5f
#define NOWHERE -1e9f
#define MOVE 6.0f
#define LEVEL 128
#define DEEPEST 0
#define FIGURES 128
#define TOUCH 0.03f
#define SOLE 4
#define RIM 2
#define FILL_STEP 900
#define KNOWN 512

static uint8_t cells[SNOW_CELLS][SNOW_CELLS];
static float heights[PLACES][PLACES];
static const void *figures[FIGURES];
static uint32_t known[KNOWN];
static int figure_count, known_count;
static float middle_x, middle_z;
static bool started, changed;

bool mood_possible(void)
{
    return !options.original && render9_active() && strstr(options.game, "winter");
}

bool mood_wanted(void)
{
    return settings.winter_mood && mood_possible();
}

void snow_animated(const void *vertices)
{
    for (int i = 0; i < figure_count; i++)
        if (figures[i] == vertices)
            return;
    if (figure_count < FIGURES)
        figures[figure_count++] = vertices;
}

static int wrapped(int cell)
{
    return cell & (SNOW_CELLS - 1);
}

static float *height_at(float x, float z)
{
    int column = (int)floorf((x - middle_x) / PLACE_SIZE) + PLACES / 2, row = (int)floorf((z - middle_z) / PLACE_SIZE) + PLACES / 2;
    return column < 0 || row < 0 || column >= PLACES || row >= PLACES ? NULL : &heights[row][column];
}

static void clear_far(void)
{
    int left = (int)floorf((middle_x - SNOW_SIZE / 2.0f) / CELL), top = (int)floorf((middle_z - SNOW_SIZE / 2.0f) / CELL);
    static int old_left, old_top;
    for (int row = 0; row < SNOW_CELLS; row++) {
        bool new_row = !started || top + row < old_top || top + row >= old_top + SNOW_CELLS;
        uint8_t *line = cells[wrapped(top + row)];
        for (int column = 0; column < SNOW_CELLS; column++)
            if (new_row || left + column < old_left || left + column >= old_left + SNOW_CELLS)
                line[wrapped(left + column)] = LEVEL;
    }
    old_left = left;
    old_top = top;
}

static void fill_up(void)
{
    static DWORD last;
    static int turn;
    DWORD now = film_ticks();
    if (now - last < FILL_STEP / 16)
        return;
    last = now;
    for (int row = turn; row < SNOW_CELLS; row += 16)
        for (int column = 0; column < SNOW_CELLS; column++) {
            uint8_t *cell = &cells[row][column];
            *cell = (uint8_t)(*cell < LEVEL ? *cell + 1 : *cell > LEVEL ? *cell - 1 : *cell);
        }
    turn = (turn + 1) % 16;
    changed = true;
}

void snow_frame(const float *eye)
{
    if (!started || fabsf(eye[0] - middle_x) > MOVE || fabsf(eye[2] - middle_z) > MOVE) {
        middle_x = floorf(eye[0]);
        middle_z = floorf(eye[2]);
        clear_far();
        for (int i = 0; i < PLACES * PLACES; i++)
            heights[0][i] = NOWHERE;
        known_count = 0;
        started = changed = true;
    }
    fill_up();
}

void snow_middle(float *x, float *z)
{
    *x = middle_x;
    *z = middle_z;
}

const uint8_t *snow_picture(bool *now_changed)
{
    *now_changed = changed;
    changed = false;
    return cells[0];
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
    float left = max(min(min(a[0], b[0]), c[0]), middle_x - edge), right = min(max(max(a[0], b[0]), c[0]), middle_x + edge);
    float top = max(min(min(a[2], b[2]), c[2]), middle_z - edge), bottom = min(max(max(a[2], b[2]), c[2]), middle_z + edge);
    for (float z = floorf(top / PLACE_SIZE) * PLACE_SIZE; z <= bottom; z += PLACE_SIZE)
        for (float x = floorf(left / PLACE_SIZE) * PLACE_SIZE; x <= right; x += PLACE_SIZE) {
            float second = ((x - a[0]) * (c[2] - a[2]) - (c[0] - a[0]) * (z - a[2])) / area, third = ((b[0] - a[0]) * (z - a[2]) - (x - a[0]) * (b[2] - a[2])) / area;
            float *height = height_at(x + 0.01f, z + 0.01f);
            if (second >= -0.01f && third >= -0.01f && second + third <= 1.01f && height)
                *height = max(*height, a[1] + second * (b[1] - a[1]) + third * (c[1] - a[1]));
        }
}

void snow_ground(const snow_mesh_t *mesh)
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

static void press(float x, float z, float depth)
{
    int column = (int)floorf(x / CELL), row = (int)floorf(z / CELL);
    for (int j = -SOLE - RIM; j <= SOLE + RIM; j++)
        for (int i = -SOLE - RIM; i <= SOLE + RIM; i++) {
            float away = sqrtf((float)(i * i + j * j));
            uint8_t *cell = &cells[wrapped(row + j)][wrapped(column + i)];
            if (away <= SOLE) {
                float edge = max(0.0f, away / SOLE - 0.35f) / 0.65f, round = 1.0f - 0.85f * edge * edge * (3.0f - 2.0f * edge);
                int value = (int)(LEVEL - (LEVEL - DEEPEST) * depth * round);
                if (value < *cell)
                    *cell = (uint8_t)value;
            } else if (away <= SOLE + RIM && *cell >= LEVEL) {
                int value = LEVEL + (int)(38.0f * depth * (1.0f - (away - SOLE) / (RIM + 1.0f)));
                if (value > *cell)
                    *cell = (uint8_t)value;
            }
        }
    changed = true;
}

void snow_figure(const snow_mesh_t *mesh, uint32_t lowest, uint32_t vertices)
{
    bool ours = false;
    for (int i = 0; i < figure_count; i++)
        ours |= figures[i] == mesh->vertices;
    if (!started || !ours)
        return;
    static DWORD told;
    float least = 1e9f;
    int pressed = 0;
    for (uint32_t i = lowest; i < lowest + vertices; i++) {
        float place[3];
        in_world(mesh->world, (const float *)(mesh->vertices + ((int32_t)i + mesh->base) * (int32_t)mesh->stride), place);
        if (fabsf(place[0] - middle_x) > SNOW_SIZE / 2.0f - 1.0f || fabsf(place[2] - middle_z) > SNOW_SIZE / 2.0f - 1.0f)
            continue;
        float ground = ground_below(place[0], place[2]);
        if (ground == NOWHERE)
            continue;
        float above = place[1] - ground;
        least = min(least, above);
        if (above > TOUCH || above < -0.5f)
            continue;
        press(place[0], place[2], min(1.0f, 0.35f + (TOUCH - above) * 14.0f));
        pressed++;
    }
    if (options.seconds && pressed && film_ticks() - told > 1000) {
        told = film_ticks();
        log_line("snow: a figure of %u corners, %d touch the ground, lowest %.3f above it, %d figures", (unsigned)vertices, pressed, least, figure_count);
    }
}
