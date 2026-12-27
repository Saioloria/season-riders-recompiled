#ifndef SR_LAUNCHER_SHARPEN_H
#define SR_LAUNCHER_SHARPEN_H

#include <SDL3/SDL.h>
#include <stdbool.h>

#define SHARPEN_TIMES 4
#define SHARPEN_LAYERS 18
#define SHARPEN_CHANNELS 64

typedef struct {
    int inputs, outputs;
    float *weights;
    float bias[SHARPEN_CHANNELS], slope[SHARPEN_CHANNELS];
} sharpen_layer_t;

bool sharpen_start(const void *network, size_t size);
const sharpen_layer_t *sharpen_layer(int number);
float sharpen_weight(const sharpen_layer_t *layer, int output, int spot, int input);
SDL_Surface *sharpen(const SDL_Surface *picture, SDL_AtomicInt *stop);

#endif
