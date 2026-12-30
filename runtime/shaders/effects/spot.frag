#version 450

layout(set = 2, binding = 0) uniform sampler2D ground_depth;

layout(set = 3, binding = 0) uniform Cover {
    vec4 limit;
};

layout(location = 0) in vec3 place;

layout(location = 0) out vec4 result;

void main()
{
    float above = texelFetch(ground_depth, ivec2(gl_FragCoord.xy), 0).r - place.z, away = length(place.xy);
    if (away > 1.0 || above < limit.y || above > limit.z)
        discard;
    result = vec4(0.0, 0.0, 0.0, 1.0 - smoothstep(0.75, 1.0, away));
}
