#version 450

layout(set = 2, binding = 0) uniform sampler2D tufts;

layout(set = 3, binding = 0) uniform Fog {
    vec4 fog_color;
};

layout(location = 0) in vec4 color;
layout(location = 1) in vec2 on_picture;

layout(location = 0) out vec4 result;

void main()
{
    vec4 found = texture(tufts, on_picture);
    float solid = clamp((found.a - 0.4) / max(fwidth(found.a), 0.001) + 0.5, 0.0, 1.0);
    if (solid < 0.1)
        discard;
    result = vec4(mix(fog_color.rgb, color.rgb * (0.55 + 0.9 * found.r), color.a), fog_color.a > 0.5 ? solid : 1.0);
}
