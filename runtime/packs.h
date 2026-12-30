#ifndef SR_PACKS_H
#define SR_PACKS_H

#include <stdbool.h>

#define PACKS 32
#define PACK_NAME 64

typedef enum { KIND_NONE, KIND_LAMP, KIND_WINDOW, KIND_WATER, KIND_GRASS, KIND_SAND, KIND_PAVING, KIND_EARTH, KIND_ROCK, KIND_BARK, KIND_WOOD, KIND_PLANK, KIND_ITEM, KIND_COURSE, KIND_LEAF, KIND_TRUNK, KIND_SWAMP, KIND_HORSE, KIND_FACE, KIND_PLANT } kind_t;

#if defined(_WIN32) || defined(SR_PORTABLE)
#include <d3d9.h>

typedef HRESULT(WINAPI *create_texture_t)(IDirect3DDevice9 *, UINT, UINT, UINT, DWORD, D3DFORMAT, D3DPOOL, IDirect3DTexture9 **, HANDLE *);

void packs_watch(IDirect3DDevice9 *device, create_texture_t create, IDirect3DTexture9 *texture, UINT width, UINT height, D3DFORMAT format);
IDirect3DBaseTexture9 *packs_instead_of(IDirect3DBaseTexture9 *texture);
kind_t packs_kind(IDirect3DBaseTexture9 *texture);
#endif

int packs_find(const char *game, char names[PACKS][PACK_NAME]);
void packs_reload(void);
void packs_turn(int step);
void packs_borrow(void);
void packs_choose(int step);
void packs_follow_settings(void);
const char *packs_first(void);
const char *packs_name(void);
int packs_count(void);
int packs_textures(void);
unsigned packs_waiting(void);

#endif
