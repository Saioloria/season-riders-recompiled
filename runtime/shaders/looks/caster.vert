#version 450
#extension GL_GOOGLE_include_directive : require

#include "../parts/wind.glsl"

layout(set = 1, binding = 0) uniform Caster {
    mat4 to_clip;
    mat4 world;
    mat4 space;
    vec4 wind;
};

layout(location = 0) in vec4 place;
layout(location = 3) in vec2 set0;

layout(location = 0) out vec2 out_place;

void main()
{
    gl_Position = wind.z > 0.5 ? space * vec4(swayed((world * vec4(place.xyz, 1.0)).xyz, world[3].xyz, wind), 1.0) : to_clip * vec4(place.xyz, 1.0);
    out_place = set0;
}
