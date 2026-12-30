#version 450

layout(set = 2, binding = 0) uniform sampler2D rough_map;
layout(set = 2, binding = 1) uniform sampler2D depth_map;

layout(set = 3, binding = 0) uniform Corners {
    vec4 lens;
    vec4 size;
    vec4 way;
};

layout(location = 0) in vec2 place;

layout(location = 0) out float result;

float depth_at(vec2 at)
{
    return lens.x / (textureLod(depth_map, at, 0.0).r - lens.y);
}

void main()
{
    float here = depth_at(place), sum = 0.0, all = 0.0;
    for (int i = -3; i <= 3; i++) {
        vec2 at = place + way.xy * size.xy * float(i);
        float weight = (4.0 - abs(float(i))) / (0.02 + abs(depth_at(at) - here) / here);
        sum += weight * textureLod(rough_map, at, 0.0).r;
        all += weight;
    }
    result = sum / all;
}
