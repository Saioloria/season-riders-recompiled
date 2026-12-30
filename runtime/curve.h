#ifndef SR_CURVE_H
#define SR_CURVE_H

#include <SDL3/SDL.h>
#include <d3d9.h>
#include <stdbool.h>

void curve_set(const D3DGAMMARAMP *ramp);
void curve_steps(const D3DGAMMARAMP *ramp, float steps[256][4]);
bool curve_draw(SDL_GPUDevice *device, SDL_GPUCommandBuffer *commands, SDL_GPUTexture *picture, SDL_GPUTexture *screen, SDL_GPUTextureFormat format, const RECT *place);

#endif
