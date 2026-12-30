#version 450
#extension GL_GOOGLE_include_directive : require

layout(set = 2, binding = 0) uniform sampler2D sky;

#include "../parts/finish.glsl"

layout(location = 0) in vec2 place;

layout(location = 0) out float result;

void main()
{
    const int STEPS = 16;
    vec2 way = (sun.xy - place) * texel.z / float(STEPS);
    float light = 0.0, fade = 1.0, whole = 0.0;
    for (int i = 0; i < STEPS; i++) {
        vec2 at = place + way * float(i);
        light += fade * (all(equal(clamp(at, 0.0, 1.0), at)) ? textureLod(sky, at, 0.0).r : 0.0);
        whole += fade;
        fade *= texel.w;
    }
    result = light / whole;
}
