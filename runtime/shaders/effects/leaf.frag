#version 450
#extension GL_GOOGLE_include_directive : require

layout(location = 0) in vec2 place;
layout(location = 1) in vec4 color;

layout(location = 0) out vec4 result;

#include "../parts/leaf.glsl"

void main()
{
    float edge = leaf_edge(place), soft = max(fwidth(edge), 0.0001);
    result = vec4(leaf_color(color.rgb, place), min(color.a * 1.6, 1.0) * clamp(edge / soft + 0.5, 0.0, 1.0));
    if (result.a < 0.01)
        discard;
}
