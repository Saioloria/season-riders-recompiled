#include "snow.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include "film.h"
#include "log.h"
#include "looks.h"
#include "options.h"
#include "packs.h"
#include "render9.h"
#include "settings.h"
#include "start.h"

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
#define PLANTED 1.1f
#define HOOF 3
#define BENT 0.45f
#define RIM 2
#define FILL_STEP 900
#define KNOWN 512
#define HEAD_AHEAD 0.6f
#define FASTEST 30.0f
#define NEAR_GROUND 0.12f

static uint8_t cells[SNOW_CELLS][SNOW_CELLS];
static float heights[PLACES][PLACES];
static unsigned frames;
typedef struct {
    const void *vertices;
    float (*now)[2], (*before)[2];
    uint32_t count;
    uint64_t at, step;
    float middle[3], phase, owed;
    uint32_t mouth, size;
    unsigned frame;
    bool placed, speaks;
} figure_t;

static figure_t figures[FIGURES];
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
    return settings.winter_mood && mood_possible() && start_in_game();
}

bool snow_wanted(void)
{
    return mood_wanted() || looks_tracks();
}

static figure_t *find_figure(const void *vertices)
{
    for (int i = 0; i < figure_count; i++)
        if (figures[i].vertices == vertices)
            return &figures[i];
    return NULL;
}

bool snow_is_figure(const void *vertices)
{
    return find_figure(vertices) != NULL;
}

void snow_animated(const void *vertices)
{
    figure_t *figure = find_figure(vertices);
    if (!figure && figure_count < FIGURES) {
        figure = &figures[figure_count++];
        figure->vertices = vertices;
    }
    if (!figure || (figure->at && figure->frame == frames))
        return;
    figure->frame = frames;
    float(*old)[2] = figure->before;
    figure->before = figure->now;
    figure->now = old;
    uint64_t now = film_nanoseconds();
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
    frames++;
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

static void press(float x, float z, float depth, int sole)
{
    int column = (int)floorf(x / CELL), row = (int)floorf(z / CELL);
    for (int j = -sole - RIM; j <= sole + RIM; j++)
        for (int i = -sole - RIM; i <= sole + RIM; i++) {
            float away = sqrtf((float)(i * i + j * j));
            uint8_t *cell = &cells[wrapped(row + j)][wrapped(column + i)];
            if (away <= sole) {
                bool beside = away > HOOF;
                float reach = beside ? (away - HOOF) / (sole - HOOF) : away / HOOF, edge = beside ? reach : max(0.0f, reach - 0.35f) / 0.65f, round = 1.0f - (beside ? 1.0f : sole > HOOF ? 0.35f : 0.85f) * edge * edge * (3.0f - 2.0f * edge);
                int value = (int)(LEVEL - (LEVEL - DEEPEST) * round * (beside ? BENT : sole > HOOF ? max(depth, 0.85f) : depth));
                if (value < *cell)
                    *cell = (uint8_t)value;
            } else if (sole <= SOLE && away <= sole + RIM && *cell >= LEVEL) {
                int value = LEVEL + (int)(38.0f * depth * (1.0f - (away - sole) / (RIM + 1.0f)));
                if (value > *cell)
                    *cell = (uint8_t)value;
            }
        }
    changed = true;
}

bool snow_height(float x, float z, float *height)
{
    *height = started ? ground_below(x, z) : NOWHERE;
    return *height != NOWHERE;
}

static void corner_of(const snow_mesh_t *mesh, uint32_t number, float *place)
{
    in_world(mesh->world, (const float *)(mesh->vertices + ((int32_t)number + mesh->base) * (int32_t)mesh->stride), place);
}

static void find_mouth(figure_t *figure, const snow_mesh_t *mesh, uint32_t lowest, uint32_t vertices)
{
    float highest[3] = {0, NOWHERE, 0}, bottom = 1e9f, furthest = NOWHERE;
    for (uint32_t i = lowest; i < lowest + vertices; i++) {
        float place[3];
        corner_of(mesh, i, place);
        bottom = min(bottom, place[1]);
        if (place[1] > highest[1])
            memcpy(highest, place, sizeof highest);
    }
    float ahead[2] = {highest[0] - figure->middle[0], highest[2] - figure->middle[2]}, long_way = sqrtf(ahead[0] * ahead[0] + ahead[1] * ahead[1]);
    figure->size = vertices;
    figure->speaks = long_way > HEAD_AHEAD;
    for (uint32_t i = lowest; i < lowest + vertices && figure->speaks; i++) {
        float place[3];
        corner_of(mesh, i, place);
        float on = (place[0] - figure->middle[0]) * ahead[0] + (place[2] - figure->middle[2]) * ahead[1];
        if (place[1] > bottom + 0.5f * (highest[1] - bottom) && on > furthest) {
            furthest = on;
            figure->mouth = i;
        }
    }
    if (options.seconds && figure->speaks) {
        float place[3];
        corner_of(mesh, figure->mouth, place);
        log_line("snow: a horse breathes at %.2f %.2f %.2f, its middle is %.2f %.2f %.2f, its ears %.2f above the ground, it looks to %.2f %.2f, its own way is %.2f %.2f", place[0], place[1], place[2], figure->middle[0], figure->middle[1], figure->middle[2], highest[1] - bottom, ahead[0] / long_way, ahead[1] / long_way, mesh->world[8], mesh->world[10]);
    }
}

static void breathe(figure_t *figure, const snow_mesh_t *mesh, uint32_t lowest, uint32_t vertices, int kind, const float *way, float seconds)
{
    static float ahead[3] = {0, 0, 1};
    float mouth[3], speed = sqrtf(way[0] * way[0] + way[2] * way[2]);
    bool horse = kind == KIND_HORSE;
    if (horse && (!figure->speaks || figure->size != vertices))
        find_mouth(figure, mesh, lowest, vertices);
    if (horse && !figure->speaks)
        return;
    memcpy(mouth, figure->middle, sizeof mouth);
    if (horse) {
        corner_of(mesh, figure->mouth, mouth);
        float x = mouth[0] - figure->middle[0], z = mouth[2] - figure->middle[2], away = sqrtf(x * x + z * z);
        ahead[0] = away > 0.0f ? x / away : 0.0f;
        ahead[2] = away > 0.0f ? z / away : 1.0f;
    } else {
        for (int i = 0; i < 3; i++)
            mouth[i] += ahead[i] * 0.12f;
        mouth[1] -= 0.05f;
    }
    figure->phase = fmodf(figure->phase + seconds * (0.28f + min(speed, 10.0f) * (horse ? 0.1f : 0.02f)), 1.0f);
    figure->owed = figure->phase < 0.4f ? min(figure->owed + seconds * (horse ? 15.0f : 9.0f), 2.0f) : 0.0f;
    for (; figure->owed >= 1.0f; figure->owed -= 1.0f)
        looks_breath(mouth, ahead, way, horse ? 1.0f : 0.55f);
}

void snow_figure(const snow_mesh_t *mesh, uint32_t lowest, uint32_t vertices, int kind)
{
    figure_t *figure = find_figure(mesh->vertices);
    bool hoofs = looks_tracks();
    if (!started || !figure || !make_room(figure, (uint32_t)((int32_t)(lowest + vertices) + mesh->base)))
        return;
    static DWORD told;
    float least = 1e9f, middle[3] = {0}, lowest_place[3] = {0}, way[3], seconds = (float)figure->step / 1e9f;
    int pressed = 0, seen = 0;
    for (uint32_t i = lowest; i < lowest + vertices; i++) {
        float place[3];
        in_world(mesh->world, (const float *)(mesh->vertices + ((int32_t)i + mesh->base) * (int32_t)mesh->stride), place);
        if (fabsf(place[0] - middle_x) > SNOW_SIZE / 2.0f - 1.0f || fabsf(place[2] - middle_z) > SNOW_SIZE / 2.0f - 1.0f)
            continue;
        for (int k = 0; k < 3; k++)
            middle[k] += place[k];
        seen++;
        float ground = ground_below(place[0], place[2]);
        if (ground == NOWHERE)
            continue;
        float above = place[1] - ground;
        bool planted = is_planted(figure, (uint32_t)((int32_t)i + mesh->base), place);
        if (above < least) {
            least = above;
            memcpy(lowest_place, place, sizeof lowest_place);
        }
        if (above > TOUCH || above < -0.5f || (hoofs && !planted))
            continue;
        press(place[0], place[2], min(1.0f, 0.35f + (TOUCH - above) * 14.0f), hoofs ? looks_sole() : SOLE);
        pressed++;
    }
    for (int k = 0; k < 3; k++) {
        middle[k] /= (float)max(seen, 1);
        way[k] = figure->placed && seconds > 0.0f ? (middle[k] - figure->middle[k]) / seconds : 0.0f;
        figure->middle[k] = middle[k];
    }
    figure->placed = seen > 0;
    bool steady = seen && seconds > 0.0f && seconds < 0.2f && way[0] * way[0] + way[1] * way[1] + way[2] * way[2] < FASTEST * FASTEST;
    if (steady && least < NEAR_GROUND && kind == KIND_HORSE)
        looks_hoof(lowest_place, way, seconds);
    if (steady && (kind == KIND_HORSE || kind == KIND_FACE) && looks_breathes())
        breathe(figure, mesh, lowest, vertices, kind, way, seconds);
    if (options.seconds && pressed && film_ticks() - told > 1000) {
        told = film_ticks();
        log_line("snow: a figure of %u corners, %d touch the ground, lowest %.3f above it, %d figures", (unsigned)vertices, pressed, least, figure_count);
    }
}
