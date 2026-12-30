#version 450

layout(location = 0) in vec3 place;
layout(location = 1) in vec4 color;

layout(location = 0) out vec4 result;

void main()
{
    float edge = 1.0 - smoothstep(0.0, 1.0, length(place.xy));
    result = vec4(color.rgb, color.a * edge * edge * clamp(place.z, 0.0, 1.0));
    if (result.a < 0.004)
        discard;
}
