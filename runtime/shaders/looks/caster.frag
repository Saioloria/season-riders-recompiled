#version 450

layout(set = 2, binding = 0) uniform sampler2D picture;

layout(set = 3, binding = 0) uniform Cut {
    vec4 limit;
};

layout(location = 0) in vec2 place;

void main()
{
    if (limit.x > 0.0 && texture(picture, place).a < limit.x)
        discard;
}
