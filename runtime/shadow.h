#ifndef SR_SHADOW_H
#define SR_SHADOW_H

#include <d3d9.h>
#include <stdbool.h>

void shadow_attach(IDirect3DVertexBuffer9 *buffer, UINT size, bool dynamic);

#endif
