#version 450

layout(set = 1, binding = 0) uniform Thing {
    mat4 to_clip;
};

layout(location = 0) in vec3 place;
layout(location = 3) in vec2 on_picture;

layout(location = 0) out vec2 out_picture;

void main()
{
    gl_Position = to_clip * vec4(place, 1.0);
    out_picture = on_picture;
}
