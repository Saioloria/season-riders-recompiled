#ifndef SR_LAUNCHER_PLACES_H
#define SR_LAUNCHER_PLACES_H

#include <SDL3/SDL.h>

typedef enum {
    PLACE_GAME, PLACE_SIGN = 4, PLACE_SAVES, PLACE_SOUND, PLACE_PICTURE, PLACE_CONTROLS, PLACE_LANGUAGE, PLACE_DISC,
    PLACE_LAMP, PLACE_ABOUT, PLACE_QUIT, PLACES
} place_t;

typedef struct {
    SDL_FRect thing, plate;
} place_area_t;

extern const place_area_t places[PLACES];

#endif
