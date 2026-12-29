#version 450

layout(set = 2, binding = 0) uniform sampler2D picture;
layout(set = 2, binding = 1) uniform sampler2D ground_depth;

layout(set = 3, binding = 0) uniform Cut {
    vec4 limit;
};

layout(location = 0) in vec2 place;

layout(location = 0) out vec4 result;

void main()
{
    float above = texelFetch(ground_depth, ivec2(gl_FragCoord.xy), 0).r - gl_FragCoord.z;
    if (above < limit.y || above > limit.z || (limit.x > 0.0 && texture(picture, place).a < limit.x))
        discard;
    result = vec4(0.0, 0.0, 0.0, 1.0);
}
