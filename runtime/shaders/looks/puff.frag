#version 450
#extension GL_GOOGLE_include_directive : require

layout(set = 2, binding = 0) uniform sampler2DShadow roof_map;
layout(set = 2, binding = 1) uniform sampler2D depth_map;

layout(set = 3, binding = 0) uniform Puffs {
    mat4 roof_space;
    vec4 lens;
    vec4 screen;
};

layout(location = 0) in vec3 place;
layout(location = 1) in vec4 color;
layout(location = 2) flat in vec4 world;

layout(location = 0) out vec4 result;

#include "../parts/leaf.glsl"
#include "../parts/open.glsl"

const float WISP = 2.0, LITTER = 3.0, SNOW = 4.0;

void main()
{
    float edge = 1.0 - smoothstep(0.0, 1.0, length(place.xy));
    vec3 shown = color.rgb;
    if (world.w == LITTER) {
        edge = smoothstep(0.0, 0.08, leaf_edge(place.xy));
        shown = leaf_color(color.rgb, place.xy);
    } else {
        float behind = lens.x / (textureLod(depth_map, gl_FragCoord.xy * screen.xy, 0.0).r - lens.y);
        edge *= edge * clamp((behind - place.z) / 0.3 + 0.35, 0.0, 1.0);
    }
    if (world.w == WISP || world.w == SNOW)
        edge *= open_above(world.xyz, roof_space);
    result = vec4(shown, color.a * edge);
    if (result.a < 0.004)
        discard;
}
