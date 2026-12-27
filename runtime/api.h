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
void api_give_up(void);
bool api_failed(int graphics);
void api_forget_failure(void);
bool api_works(int graphics);

#endif
