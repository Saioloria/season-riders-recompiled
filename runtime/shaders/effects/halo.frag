#version 450

layout(location = 0) in vec2 on_halo;
layout(location = 1) in float strength;

layout(location = 0) out vec4 result;

void main()
{
    float away = length(on_halo), soft = max(1.0 - away, 0.0);
    float light = min(soft * soft * 0.5 + pow(soft, 6.0) * 0.8, 1.0) * strength;
    result = vec4(mix(vec3(1.0, 0.70, 0.34), vec3(1.0, 0.90, 0.66), pow(soft, 5.0)) * light, light * 0.82);
}
