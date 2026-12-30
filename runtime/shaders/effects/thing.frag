#version 450

layout(set = 2, binding = 0) uniform sampler2D picture;

layout(set = 3, binding = 0) uniform Cut {
    vec4 cut;
};

layout(location = 0) in vec2 on_picture;

void main()
{
    if (cut.x > 0.0 && texture(picture, on_picture).a < cut.x)
        discard;
}
