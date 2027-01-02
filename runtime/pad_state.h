#ifndef SR_PAD_STATE_H
#define SR_PAD_STATE_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float move_x, move_y;
    float camera_x, camera_y;
    unsigned jump, brake, menu, behind, faster, slower;
    bool sprint, slows, mount, in_use, by_keys, by_pointer, standing, jumping, may_jump, clicks;
    uint32_t world_seen, ridden_seen, place_seen, stopped;
    float place[3];
} pad_state_t;

extern pad_state_t pad_state;

bool pad_state_riding(void);

#endif
