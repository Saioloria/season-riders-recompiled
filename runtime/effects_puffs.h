#ifndef SR_EFFECTS_PUFFS_H
#define SR_EFFECTS_PUFFS_H

#include "snow.h"

void puffs_use(bool how);
bool puffs_wanted(void);
void puffs_hoof(const float *place, const float *way);
void puffs_breathe(const snow_mesh_t *mesh, uint32_t lowest, uint32_t vertices, int kind, const float *middle, const float *way, float seconds);

#endif
