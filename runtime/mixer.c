#include "mixer.h"

#include <math.h>
#include <string.h>

#define PI 3.14159265f
#define SILENT (-10000)
#define LOUD 0.7f
#define FRONT_LEFT 0
#define FRONT_RIGHT 1

typedef struct {
    int channel;
    float angle;
} speaker_t;

const place_t mixer_default_place = {{0, 0, 0}, {0, 0, 1}, 1.0f, 1000000000.0f, 360, 360, 0};

static float dot(vector_t a, vector_t b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

static vector_t cross(vector_t a, vector_t b)
{
    return (vector_t){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

static float factor_of(float volume)
{
    return volume <= SILENT ? 0.0f : powf(10.0f, volume / 2000.0f);
}

uint32_t mixer_frames(const voice_t *voice)
{
    return voice->size / (uint32_t)(voice->channels * voice->bits / 8);
}

static float distance_gain(const voice_t *voice, float distance)
{
    const place_t *place = &voice->place;
    if (distance >= place->farthest)
        return voice->silent_when_far ? 0.0f : place->nearest / place->farthest;
    return distance <= place->nearest ? 1.0f : place->nearest / distance;
}

static float cone_gain(const place_t *place, vector_t to_ear, float distance)
{
    float length = sqrtf(dot(place->cone_direction, place->cone_direction));
    if (place->inner_cone >= 360 || distance <= 0.0f || length <= 0.0f)
        return 1.0f;
    float cosine = dot(place->cone_direction, to_ear) / (length * distance);
    float angle = acosf(fmaxf(-1.0f, fminf(1.0f, cosine))) * 360.0f / PI;
    if (angle <= (float)place->inner_cone)
        return 1.0f;
    if (angle >= (float)place->outer_cone)
        return factor_of((float)place->cone_volume);
    float part = (angle - (float)place->inner_cone) / (float)(place->outer_cone - place->inner_cone);
    return factor_of(part * (float)place->cone_volume);
}

static int speakers_of(int channels, const speaker_t **speakers)
{
    static const speaker_t four[] = {{0, -45}, {1, 45}, {3, 135}, {2, 225}};
    static const speaker_t six[] = {{0, -30}, {2, 0}, {1, 30}, {5, 110}, {4, 250}};
    static const speaker_t eight[] = {{0, -30}, {2, 0}, {1, 30}, {7, 90}, {5, 150}, {4, 210}, {6, 270}};
    *speakers = channels == 4 ? four : channels == 6 ? six : eight;
    return channels == 4 ? 4 : channels == 6 ? 5 : 7;
}

static void pan_around(float angle, float gain, int channels, float *gains)
{
    const speaker_t *speakers;
    int count = speakers_of(channels, &speakers);
    for (int i = 0; i < count; i++) {
        const speaker_t *left = &speakers[i], *right = &speakers[(i + 1) % count];
        float width = right->angle - left->angle + (i + 1 == count ? 360.0f : 0.0f);
        float inside = fmodf(angle - left->angle + 720.0f, 360.0f);
        if (inside >= width)
            continue;
        gains[left->channel] = gain * sqrtf(2.0f) * cosf(inside / width * PI / 2.0f);
        gains[right->channel] = gain * sqrtf(2.0f) * sinf(inside / width * PI / 2.0f);
        return;
    }
}

static void place_sound(const voice_t *voice, const ear_t *ear, float gain, int channels, float *gains)
{
    vector_t way = {voice->place.position.x - ear->position.x, voice->place.position.y - ear->position.y,
                    voice->place.position.z - ear->position.z};
    float distance = sqrtf(dot(way, way));
    vector_t back = {-way.x, -way.y, -way.z}, right = cross(ear->top, ear->front);
    float right_length = sqrtf(dot(right, right)), front_length = sqrtf(dot(ear->front, ear->front));
    float side = 0.0f, ahead = 1.0f;
    gain *= distance_gain(voice, distance) * cone_gain(&voice->place, back, distance);
    if (distance > 0.0f && right_length > 0.0f && front_length > 0.0f) {
        side = dot(way, right) / (distance * right_length);
        ahead = dot(way, ear->front) / (distance * front_length);
    }
    if (channels >= 4) {
        pan_around(atan2f(side, ahead) * 180.0f / PI, gain, channels, gains);
        return;
    }
    gains[FRONT_LEFT] = gain * (side > 0.0f ? cosf(side * PI / 2.0f) : 1.0f);
    gains[FRONT_RIGHT] = gain * (side < 0.0f ? cosf(side * PI / 2.0f) : 1.0f);
}

void mixer_gains(const voice_t *voice, const ear_t *ear, int channels, float gains[2][MIXER_CHANNELS])
{
    float gain = factor_of((float)voice->volume);
    memset(gains, 0, 2 * sizeof gains[0]);
    if (voice->spatial) {
        place_sound(voice, ear, gain / (float)voice->channels, channels, gains[0]);
        if (voice->channels == 2)
            memcpy(gains[1], gains[0], sizeof gains[0]);
        return;
    }
    float left = gain * factor_of((float)(voice->pan > 0 ? -voice->pan : 0));
    float right = gain * factor_of((float)(voice->pan < 0 ? voice->pan : 0));
    gains[0][FRONT_LEFT] = left;
    gains[voice->channels - 1][FRONT_RIGHT] = right;
}

static float sample(const voice_t *voice, int64_t frame, uint32_t frames, int channel)
{
    if (frame < 0 || frame >= (int64_t)frames) {
        if (!voice->looping)
            return 0.0f;
        frame = (frame + frames) % frames;
    }
    size_t index = (size_t)frame * (size_t)voice->channels + (size_t)channel;
    if (voice->bits == 8)
        return ((float)voice->data[index] - 128.0f) / 128.0f;
    return (float)((const int16_t *)(const void *)voice->data)[index] / 32768.0f;
}

static float between(const voice_t *voice, int64_t frame, float part, uint32_t frames, int channel)
{
    float a = sample(voice, frame - 1, frames, channel), b = sample(voice, frame, frames, channel);
    float c = sample(voice, frame + 1, frames, channel), d = sample(voice, frame + 2, frames, channel);
    float slope = (c - a) * 0.5f, next_slope = (d - b) * 0.5f, step = b - c;
    return ((slope + next_slope + 2.0f * step) * part - (2.0f * slope + next_slope + 3.0f * step)) * part * part +
           slope * part + b;
}

static float soften(float value)
{
    float size = fabsf(value);
    if (size <= LOUD)
        return value;
    float over = (size - LOUD) / (1.0f - LOUD);
    return copysignf(LOUD + (1.0f - LOUD) * over / (1.0f + over), value);
}

static bool is_silent(const float gains[2][MIXER_CHANNELS])
{
    for (int i = 0; i < MIXER_CHANNELS; i++)
        if (gains[0][i] != 0.0f || gains[1][i] != 0.0f)
            return false;
    return true;
}

static void add_voice(voice_t *voice, float wanted[2][MIXER_CHANNELS], float *output, int channels, int frames,
                      int rate)
{
    uint32_t length = mixer_frames(voice);
    double step = (double)voice->frequency / rate;
    float change[2][MIXER_CHANNELS];
    if (!voice->started)
        memcpy(voice->gains, wanted, sizeof voice->gains);
    voice->started = true;
    bool silent = is_silent(voice->gains) && is_silent(wanted);
    for (int from = 0; from < 2; from++)
        for (int to = 0; to < MIXER_CHANNELS; to++)
            change[from][to] = (wanted[from][to] - voice->gains[from][to]) / (float)frames;
    for (int i = 0; i < frames; i++) {
        int64_t frame = (int64_t)voice->position;
        float part = (float)(voice->position - (double)frame);
        for (int from = 0; !silent && from < voice->channels; from++) {
            float value = between(voice, frame, part, length, from);
            for (int to = 0; to < channels; to++)
                output[i * channels + to] += value * (voice->gains[from][to] + change[from][to] * (float)i);
        }
        voice->position += step;
        if (voice->position < length)
            continue;
        if (!voice->looping) {
            voice->position = 0.0;
            voice->playing = false;
            break;
        }
        voice->position = fmod(voice->position, length);
    }
    memcpy(voice->gains, wanted, sizeof voice->gains);
}

void mixer_mix(voice_t *voices, const ear_t *ear, bool focused, float *output, int channels, int frames, int rate)
{
    memset(output, 0, (size_t)(channels * frames) * sizeof *output);
    for (voice_t *voice = voices; voice; voice = voice->next) {
        float wanted[2][MIXER_CHANNELS] = {0};
        if (!voice->playing || !mixer_frames(voice))
            continue;
        if (focused || voice->in_background)
            mixer_gains(voice, ear, channels, wanted);
        add_voice(voice, wanted, output, channels, frames, rate);
    }
    for (int i = 0; i < channels * frames; i++)
        output[i] = soften(output[i]);
}
