#version 450

layout(set = 2, binding = 0) uniform sampler2D picture;
layout(set = 2, binding = 1) uniform sampler2D ground_depth;

layout(set = 3, binding = 0) uniform Cover {
    vec4 limit;
    vec4 surface;
};

layout(location = 0) in vec2 on_picture;

layout(location = 0) out vec4 result;

void main()
{
    float above = texelFetch(ground_depth, ivec2(gl_FragCoord.xy), 0).r - gl_FragCoord.z;
    if (above < limit.y || above > limit.z || (limit.x > 0.0 && texture(picture, on_picture).a < limit.x))
        discard;
    result = surface;
}
