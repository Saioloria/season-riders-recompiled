#version 450
#extension GL_GOOGLE_include_directive : require

#include "../parts/wind.glsl"

layout(set = 1, binding = 0) uniform Thing {
    mat4 space;
    mat4 world;
    vec4 wind;
};

layout(location = 0) in vec3 place;
layout(location = 3) in vec2 on_picture;

layout(location = 0) out vec2 out_picture;

void main()
{
    vec3 at = swayed((world * vec4(place, 1.0)).xyz, world[3].xyz, on_picture.y, wind);
    gl_Position = space * vec4(at, 1.0);
    out_picture = on_picture;
}
