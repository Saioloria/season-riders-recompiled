#ifndef SR_MAC_H
#define SR_MAC_H

#include <stdbool.h>

#ifdef __APPLE__
bool mac_is_swipe(bool *glides);
void mac_hide_pointer(bool hidden);
bool mac_shows_pointer(void);
#else
static inline bool mac_is_swipe(bool *glides)
{
    *glides = false;
    return false;
}

static inline void mac_hide_pointer(bool hidden)
{
    (void)hidden;
}

static inline bool mac_shows_pointer(void)
{
    return false;
}
#endif

#endif
