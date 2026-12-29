#ifndef SR_DIRECT3D_H
#define SR_DIRECT3D_H

#include <stdbool.h>
#include <stdint.h>
#include <windows.h>

void *WINAPI direct3d_create(UINT version);
bool direct3d_request_picture(const char *path, const char *before);
unsigned direct3d_frames(void);
int direct3d_is_quick(uint32_t address);
void direct3d_find_itself(void);
void direct3d_keep_hooks(void);
bool direct3d_can_resize(void);
bool direct3d_project(const float *place, float *x, float *y);
void direct3d_camera_axes(float *right, float *up);

#endif
