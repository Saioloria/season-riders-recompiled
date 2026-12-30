#version 450
#extension GL_GOOGLE_include_directive : require

layout(set = 2, binding = 0) uniform sampler2D picture;

#include "../parts/finish.glsl"

layout(location = 0) in vec2 place;

layout(location = 0) out vec4 result;

void main()
{
    vec4 sum = vec4(0.0);
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++)
            sum += textureLod(picture, place + vec2(x, y) * texel.xy, 0.0) * float((2 - abs(x)) * (2 - abs(y))) / 16.0;
    result = vec4(sum.rgb, 1.0);
}
