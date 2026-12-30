#version 450
#extension GL_GOOGLE_include_directive : require

layout(set = 2, binding = 0) uniform sampler2D picture;

#include "../parts/finish.glsl"

layout(location = 0) in vec2 place;

layout(location = 0) out vec4 result;

vec4 taken(vec2 at)
{
    vec4 found = textureLod(picture, at, 0.0);
    if (texel.z < 0.5)
        return found;
    float top = max(found.r, max(found.g, found.b));
    return vec4(found.rgb * (texel.w + (1.0 - texel.w) * smoothstep(0.62, 1.0, top)), dot(found.rgb, GRAY));
}

void main()
{
    vec2 step_one = texel.xy;
    vec4 sum = taken(place) * 0.125;
    for (int i = 0; i < 4; i++) {
        vec2 corner = vec2(i & 1, i >> 1) * 2.0 - 1.0;
        sum += taken(place + corner * step_one) * 0.125;
        sum += taken(place + corner * step_one * 2.0) * 0.03125;
        sum += taken(place + (i < 2 ? vec2(corner.x * 2.0, 0.0) : vec2(0.0, corner.x * 2.0)) * step_one) * 0.0625;
    }
    result = sum;
}
