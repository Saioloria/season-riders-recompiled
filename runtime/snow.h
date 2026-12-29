#ifndef SR_SNOW_H
#define SR_SNOW_H

#include <stdbool.h>
#include <stdint.h>

#define SNOW_CELLS 1024
#define SNOW_SIZE 40.96f

typedef struct {
    const uint8_t *vertices;
    const uint16_t *indices;
    const float *world;
    uint32_t stride, first, count;
    int32_t base;
    bool strip;
} snow_mesh_t;

bool mood_possible(void);
bool mood_wanted(void);
bool snow_wanted(void);
void snow_animated(const void *vertices);
bool snow_is_figure(const void *vertices);
void snow_frame(const float *eye);
void snow_ground(const snow_mesh_t *mesh);
void snow_figure(const snow_mesh_t *mesh, uint32_t lowest, uint32_t vertices, int kind);
bool snow_height(float x, float z, float *height);
const uint8_t *snow_picture(bool *changed);
void snow_middle(float *x, float *z);

#endif
