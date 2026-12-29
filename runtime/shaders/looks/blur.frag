#version 450

layout(set = 2, binding = 0) uniform sampler2D picture;

layout(set = 3, binding = 0) uniform Finish {
    vec4 amount;
    vec4 sun_at;
    vec4 sun_color;
    vec4 gain;
    vec4 texel;
};

layout(location = 0) in vec2 place;

layout(location = 0) out vec4 result;

void main()
{
    const float weights[4] = float[](0.1964, 0.2969, 0.0945, 0.0104), steps[4] = float[](0.0, 1.4118, 3.2941, 5.1765);
    vec4 sum = textureLod(picture, place, 0.0) * weights[0];
    for (int i = 1; i < 4; i++)
        sum += (textureLod(picture, place + texel.zw * steps[i], 0.0) + textureLod(picture, place - texel.zw * steps[i], 0.0)) * weights[i];
    result = sum;
}
