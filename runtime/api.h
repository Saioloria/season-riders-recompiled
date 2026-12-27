#ifndef SR_API_H
#define SR_API_H

#include <d3d9.h>
#include <stdbool.h>

IDirect3D9Ex *api_create(UINT version);
const char *api_name(void);
bool api_is_plain(void);
void api_frame(bool shown);
void api_no_device(void);
void api_ended(void);
bool api_vulkan_failed(void);
void api_forget_failure(void);
bool api_can_vulkan(void);
bool api_is_probe(int argc, char **argv);
int api_probe(void);

#endif
