#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "knock.h"
#include "mixer.h"

#define RATE 48000
#define FRAMES 480

static const ear_t ear = {{0, 0, 0}, {0, 0, 1}, {0, 1, 0}};
static int16_t tone[4800], steady[4800];
static float output[FRAMES * MIXER_CHANNELS];
static int failures;

static void expect(const char *what, bool right)
{
    if (right)
        return;
    printf("wrong: %s\n", what);
    failures++;
}

static bool near_to(float a, float b)
{
    return fabsf(a - b) < 0.002f;
}

static voice_t voice_with(int16_t *data, uint32_t size)
{
    voice_t voice = {0};
    voice.data = (uint8_t *)data;
    voice.size = size;
    voice.channels = 1;
    voice.bits = 16;
    voice.frequency = RATE;
    voice.playing = true;
    voice.looping = true;
    voice.place = mixer_default_place;
    return voice;
}

static void gains_at(float x, float z, int channels, float gains[2][MIXER_CHANNELS])
{
    voice_t voice = voice_with(steady, sizeof steady);
    voice.spatial = true;
    voice.place.position = (vector_t){x, 0, z};
    mixer_gains(&voice, &ear, channels, gains);
}

static void test_stereo_place(void)
{
    float one[2][MIXER_CHANNELS], both[2][MIXER_CHANNELS];
    voice_t voice = voice_with(steady, sizeof steady);
    voice.spatial = true;
    voice.place.position = (vector_t){0.5f, 0, 2};
    mixer_gains(&voice, &ear, 2, one);
    voice.channels = 2;
    mixer_gains(&voice, &ear, 2, both);
    expect("both halves of a stereo sound come from its place", near_to(both[0][0], both[1][0]) && near_to(both[0][1], both[1][1]));
    expect("a stereo sound at a place is as loud as one with a single channel", near_to(both[0][0] + both[1][0], one[0][0]) && near_to(both[0][1] + both[1][1], one[0][1]));
}

static void test_places(void)
{
    float gains[2][MIXER_CHANNELS];
    gains_at(0, 1, 2, gains);
    expect("a sound ahead is the same on both sides", near_to(gains[0][0], 1) && near_to(gains[0][1], 1));
    gains_at(1, 0, 2, gains);
    expect("a sound on the right is only on the right", near_to(gains[0][0], 0) && near_to(gains[0][1], 1));
    gains_at(-1, 0, 2, gains);
    expect("a sound on the left is only on the left", near_to(gains[0][0], 1) && near_to(gains[0][1], 0));
    gains_at(0, 4, 2, gains);
    expect("four times as far is a quarter as loud", near_to(gains[0][0], 0.25f));
    gains_at(0, -1, 6, gains);
    expect("a sound behind comes from the speakers behind",
           near_to(gains[0][0], 0) && near_to(gains[0][3], 0) && near_to(gains[0][4], 1) && near_to(gains[0][5], 1));
    for (int angle = 0; angle < 360; angle += 7) {
        float power = 0, turn = (float)angle * 3.14159265f / 180.0f;
        gains_at(sinf(turn), cosf(turn), 8, gains);
        for (int i = 0; i < 8; i++)
            power += gains[0][i] * gains[0][i];
        expect("a sound is as loud in every direction", near_to(power, 2));
    }
}

static void test_far_and_cone(void)
{
    float gains[2][MIXER_CHANNELS];
    voice_t voice = voice_with(steady, sizeof steady);
    voice.spatial = true;
    voice.place.position = (vector_t){0, 0, 40};
    voice.place.nearest = 4;
    voice.place.farthest = 30;
    mixer_gains(&voice, &ear, 2, gains);
    expect("behind the last distance a sound gets no quieter", near_to(gains[0][0], 4.0f / 30.0f));
    voice.silent_when_far = true;
    mixer_gains(&voice, &ear, 2, gains);
    expect("or it is silent, if the game wants that", gains[0][0] == 0.0f);
    voice.place.position.z = 1;
    voice.place.inner_cone = 90;
    voice.place.outer_cone = 180;
    voice.place.cone_volume = -2000;
    mixer_gains(&voice, &ear, 2, gains);
    expect("a sound that looks away is quieter", near_to(gains[0][0], 0.1f));
    voice.place.cone_direction.z = -1;
    mixer_gains(&voice, &ear, 2, gains);
    expect("a sound that looks at the ear is loud", near_to(gains[0][0], 1));
}

static float loudest_step(void)
{
    float step = 0;
    for (int i = 1; i < FRAMES; i++)
        step = fmaxf(step, fabsf(output[i * 2] - output[i * 2 - 2]));
    return step;
}

static void test_playing(void)
{
    voice_t voice = voice_with(tone, sizeof tone);
    voice.frequency = RATE / 2;
    mixer_mix(&voice, &ear, true, output, 2, FRAMES, RATE);
    float worst = 0;
    for (int i = 4; i < FRAMES; i++)
        worst = fmaxf(worst, fabsf(output[i * 2] - 0.5f * sinf((float)i * 0.05f)));
    expect("half the frequency plays half as fast, without steps", worst < 0.001f);
    expect("the position moves with the sound", near_to((float)voice.position, FRAMES / 2.0f));
    voice.position = 4799;
    voice.frequency = RATE;
    voice.looping = false;
    mixer_mix(&voice, &ear, true, output, 2, FRAMES, RATE);
    expect("a sound without a loop ends at its beginning", !voice.playing && voice.position == 0.0);
    voice = voice_with(tone, sizeof tone);
    voice.position = 4700;
    mixer_mix(&voice, &ear, true, output, 2, FRAMES, RATE);
    expect("a loop goes on", voice.playing && near_to((float)voice.position, 380));
}

static void test_changes(void)
{
    voice_t voice = voice_with(steady, sizeof steady), second = voice;
    mixer_mix(&voice, &ear, true, output, 2, FRAMES, RATE);
    expect("a sound starts at once", near_to(output[0], 0.5f));
    voice.volume = -10000;
    mixer_mix(&voice, &ear, true, output, 2, FRAMES, RATE);
    expect("a change of loudness has no step", near_to(output[0], 0.5f) && loudest_step() < 0.01f);
    mixer_mix(&voice, &ear, true, output, 2, FRAMES, RATE);
    expect("the lowest loudness is silent", output[0] == 0.0f && output[FRAMES * 2 - 1] == 0.0f);
    voice.volume = 0;
    voice.started = second.started = false;
    mixer_mix(&voice, &ear, false, output, 2, FRAMES, RATE);
    expect("without focus the game is silent but goes on", output[0] == 0.0f && voice.position > 0.0);
    voice.in_background = true;
    voice.started = false;
    mixer_mix(&voice, &ear, false, output, 2, FRAMES, RATE);
    expect("unless the sound is meant for the background", near_to(output[0], 0.5f));
    voice.next = &second;
    mixer_mix(&voice, &ear, true, output, 2, FRAMES, RATE);
    expect("many sounds never go beyond the limit", output[0] > 0.8f && output[0] < 1.0f);
}

static void test_knock(void)
{
    static int16_t samples[KNOCK_SAMPLES];
    int highest = 0;
    knock_fill(samples);
    for (int i = 0; i < KNOCK_SAMPLES; i++)
        highest = abs(samples[i]) > highest ? abs(samples[i]) : highest;
    if (highest < 18000 || highest > 18800 || abs(samples[0]) > 20 || abs(samples[KNOCK_SAMPLES - 1]) > 200) {
        printf("the knock reaches %d, begins at %d and ends at %d\n", highest, samples[0], samples[KNOCK_SAMPLES - 1]);
        failures++;
    }
}

int main(void)
{
    for (int i = 0; i < 4800; i++) {
        tone[i] = (int16_t)lroundf(16384.0f * sinf((float)i * 0.1f));
        steady[i] = 16384;
    }
    test_places();
    test_stereo_place();
    test_far_and_cone();
    test_playing();
    test_changes();
    test_knock();
    if (!failures)
        printf("the mixer is right\n");
    return failures != 0;
}
