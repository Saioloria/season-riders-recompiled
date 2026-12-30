#version 450
#extension GL_GOOGLE_include_directive : require

layout(set = 2, binding = 0) uniform sampler2D picture;
layout(set = 2, binding = 1) uniform sampler2D depth_map;

#include "../parts/finish.glsl"

layout(location = 0) in vec2 place;

layout(location = 0) out float result;

void main()
{
    float sky = 0.0;
    for (int i = 0; i < 4; i++) {
        vec2 at = place + (vec2(i & 1, i >> 1) * 2.0 - 1.0) * texel.xy;
        sky += textureLod(depth_map, at, 0.0).r >= 0.99999 ? smoothstep(0.35, 0.95, dot(textureLod(picture, at, 0.0).rgb, GRAY)) : 0.0;
    }
    vec2 away = (place - sun.xy) * vec2(sun.w, 1.0);
    result = sky * 0.25 * exp(-dot(away, away) * 2.2);
}
