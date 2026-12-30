#version 450

layout(set = 2, binding = 0) uniform sampler2D picture;
layout(std140, set = 3, binding = 0) uniform Curve
{
    vec4 steps[256];
};

layout(location = 0) in vec2 place;
layout(location = 0) out vec4 result;

void main()
{
    vec3 color = clamp(texture(picture, place).rgb, 0.0, 1.0) * 255.0;
    ivec3 low = ivec3(color), high = min(low + 1, ivec3(255));
    vec3 part = color - vec3(low);
    result.r = mix(steps[low.r].r, steps[high.r].r, part.r);
    result.g = mix(steps[low.g].g, steps[high.g].g, part.g);
    result.b = mix(steps[low.b].b, steps[high.b].b, part.b);
    result.a = 1.0;
}
