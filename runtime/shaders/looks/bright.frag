#version 450

layout(set = 2, binding = 0) uniform sampler2D picture;
layout(set = 2, binding = 1) uniform sampler2D depth_map;

layout(set = 3, binding = 0) uniform Finish {
    vec4 amount;
    vec4 sun_at;
    vec4 sun_color;
    vec4 gain;
    vec4 texel;
};

layout(location = 0) in vec2 place;

layout(location = 0) out vec4 result;

void main()
{
    vec3 sum = vec3(0.0);
    float sky = 0.0;
    for (int i = 0; i < 4; i++) {
        vec2 at = place + (vec2(i & 1, i >> 1) * 2.0 - 1.0) * texel.xy;
        vec3 found = textureLod(picture, at, 0.0).rgb;
        float top = max(found.r, max(found.g, found.b));
        sum += found * smoothstep(0.72, 1.0, top);
        sky += textureLod(depth_map, at, 0.0).r >= 0.99999 ? dot(found, vec3(0.3, 0.59, 0.11)) : 0.0;
    }
    result = vec4(sum, sky) * 0.25;
}
