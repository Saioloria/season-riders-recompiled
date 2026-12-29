#version 450

layout(set = 2, binding = 0) uniform sampler2D traced;
layout(set = 2, binding = 1) uniform sampler2D depth_map;

layout(set = 3, binding = 0) uniform Trace {
    vec4 lens;
    vec4 size;
    vec4 to_sun;
};

layout(location = 0) in vec2 place;

layout(location = 0) out vec4 result;

float depth_at(vec2 at)
{
    return lens.x / (textureLod(depth_map, at, 0.0).r - lens.y);
}

void main()
{
    float here = depth_at(place), all = 0.0;
    vec2 sum = vec2(0.0);
    for (int y = -2; y < 2; y++)
        for (int x = -2; x < 2; x++) {
            vec2 at = place + (vec2(x, y) + 0.5) * size.xy;
            float weight = 1.0 / (0.01 + abs(depth_at(at) - here) / here * 4.0);
            sum += weight * textureLod(traced, at, 0.0).rg;
            all += weight;
        }
    result = vec4(sum / all, 0.0, 1.0);
}
