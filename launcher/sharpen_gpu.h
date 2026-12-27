#ifndef SR_LAUNCHER_SHARPEN_GPU_H
#define SR_LAUNCHER_SHARPEN_GPU_H

#include <SDL3/SDL.h>
#include <stdbool.h>

bool sharpen_gpu_start(void);
bool sharpen_gpu(const Uint8 *pixels, int width, int height, int times, Uint8 *sharp);

#endif
