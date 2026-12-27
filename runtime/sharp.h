#ifndef SR_SHARP_H
#define SR_SHARP_H

#include <d3d9.h>
#include <stdbool.h>

typedef HRESULT(WINAPI *create_texture_t)(IDirect3DDevice9 *, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DTexture9 **, HANDLE *);

bool sharp_available(void);
void sharp_watch(IDirect3DDevice9 *device, create_texture_t create, IDirect3DTexture9 *texture, UINT width, UINT height, D3DFORMAT format);
IDirect3DBaseTexture9 *sharp_instead_of(IDirect3DBaseTexture9 *texture);

#endif
