#version 450

layout(set = 3, binding = 0) uniform Fog {
    vec4 fog_color;
};

layout(location = 0) in vec4 color;
layout(location = 1) in vec2 on_picture;

layout(location = 0) out vec4 result;

void main()
{
    result = vec4(mix(fog_color.rgb, color.rgb, color.a), 1.0);
}
