#ifndef SR_LOADING_H
#define SR_LOADING_H

#include <d3d9.h>
#include <stdbool.h>

typedef HRESULT (*loading_show_t)(IDirect3DDevice9 *device, bool halfway);

void loading_shaders(IDirect3DDevice9 *device, loading_show_t show);

#endif
