#ifndef SR_RENDER9_H
#define SR_RENDER9_H

#include <d3d9.h>
#include <stdbool.h>
#include <stdint.h>

IDirect3D9Ex *render9_create(const char *driver);
bool render9_active(void);
void render9_finish(void);
int render9_prepare(IDirect3DDevice9 *device, int *all);
void render9_without_looks(bool without);
bool render9_wants_kinds(void);
void render9_show_kinds(int what);
void render9_made_of(IDirect3DBaseTexture9 *texture, int kind);
void render9_hurry(bool on);
void render9_measure(bool on);
float render9_measured(void);
float render9_last_time(void);
bool render9_is_quick(uint32_t address);

#endif
