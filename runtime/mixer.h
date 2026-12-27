#ifndef SR_MIXER_H
#define SR_MIXER_H

#include <stdbool.h>
#include <stdint.h>

#define MIXER_CHANNELS 8

typedef struct {
    float x, y, z;
} vector_t;

typedef struct {
    vector_t position, cone_direction;
    float nearest, farthest;
    int inner_cone, outer_cone, cone_volume;
} place_t;

typedef struct {
    vector_t position, front, top;
} ear_t;

typedef struct voice {
    uint8_t *data;
    uint32_t size;
    int channels, bits;
    uint32_t frequency;
    double position;
    int volume, pan;
    bool playing, looping, spatial, silent_when_far, in_background;
    bool started;
    float gains[2][MIXER_CHANNELS];
    place_t place;
    struct voice *next;
} voice_t;

extern const place_t mixer_default_place;

uint32_t mixer_frames(const voice_t *voice);
void mixer_gains(const voice_t *voice, const ear_t *ear, int channels, float gains[2][MIXER_CHANNELS]);
void mixer_mix(voice_t *voices, const ear_t *ear, bool focused, float *output, int channels, int frames, int rate);

#endif
