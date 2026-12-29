#version 450
#extension GL_GOOGLE_include_directive : require

layout(set = 2, binding = 0) uniform sampler2DShadow roof_map;

layout(set = 3, binding = 0) uniform Leaves {
    mat4 roof_space;
};

layout(location = 0) in vec2 place;
layout(location = 1) in vec4 color;
layout(location = 2) flat in vec3 world;

layout(location = 0) out vec4 result;

#include "../parts/leaf.glsl"
#include "../parts/open.glsl"

void main()
{
    float edge = leaf_edge(place), soft = max(fwidth(edge), 0.0001);
    result = vec4(leaf_color(color.rgb, place), color.a * clamp(edge / soft + 0.5, 0.0, 1.0));
    if (edge < 0.0 || open_above(world + vec3(0.0, 0.3, 0.0), roof_space) < 0.5)
        discard;
}
