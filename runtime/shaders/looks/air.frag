#version 450
#extension GL_GOOGLE_include_directive : require

layout(set = 2, binding = 0) uniform sampler2DShadow roof_map;

layout(set = 3, binding = 0) uniform Air {
    mat4 roof_space;
    vec4 color;
    vec4 type;
};

layout(location = 0) in vec2 place;
layout(location = 1) in vec4 look;
layout(location = 2) flat in vec3 world;

layout(location = 0) out vec4 result;

#include "../parts/open.glsl"

const float PETAL = 2.0, FIREFLY = 3.0;

void main()
{
    float out_from = length(place), edge = 1.0 - smoothstep(0.25, 1.0, out_from);
    vec3 shown = color.rgb;
    if (type.x == PETAL) {
        edge = 1.0 - smoothstep(0.8, 1.0, length(vec2(place.x, place.y * (1.25 + 0.35 * place.x))));
        shown = mix(color.rgb, vec3(1.0, 0.98, 0.96), look.x * 0.8) * (0.92 + 0.08 * place.x);
    }
    if (type.x == FIREFLY) {
        float core = 1.0 - smoothstep(0.1, 0.3, out_from), halo = 1.0 - smoothstep(0.0, 1.0, out_from);
        edge = core + 0.5 * halo * halo;
        shown = mix(color.rgb, vec3(1.0, 1.0, 0.8), core);
    }
    result = vec4(shown, clamp(color.a * edge, 0.0, 1.0) * look.w * open_above(world, roof_space));
    if (result.a < 0.004)
        discard;
}
