#ifndef SR_DIRECT3D_H
#define SR_DIRECT3D_H

#include <stdbool.h>
#include <windows.h>

void *WINAPI direct3d_create(UINT version);
void direct3d_request_picture(const char *path);
unsigned direct3d_frames(void);
void direct3d_keep_hooks(void);
bool direct3d_can_resize(void);
bool direct3d_project(const float *place, float *x, float *y);
void direct3d_camera_axes(float *right, float *up);

#endif
