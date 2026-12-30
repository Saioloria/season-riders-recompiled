#ifndef SR_EFFECTS_TRACKS_H
#define SR_EFFECTS_TRACKS_H

#include <stdbool.h>
#include <stdint.h>

#include "settings.h"
#include "snow.h"

bool tracks_wanted(void);
bool tracks_follow(void);
void tracks_use(tracks_t how);
void tracks_animated(const void *vertices);
void tracks_frame(const float *eye);
void tracks_ground(const snow_mesh_t *mesh);
void tracks_figure(const snow_mesh_t *mesh, uint32_t lowest, uint32_t vertices, int kind);

#endif
