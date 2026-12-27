#ifndef SR_RENDER9_H
#define SR_RENDER9_H

#include <d3d9.h>
#include <stdbool.h>
#include <stdint.h>

IDirect3D9Ex *render9_create(const char *driver);
bool render9_active(void);
void render9_finish(void);
bool render9_is_quick(uint32_t address);

#endif
