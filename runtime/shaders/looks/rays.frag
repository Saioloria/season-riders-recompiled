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
    const int STEPS = 28;
    vec2 way = (sun_at.xy - place) * 0.8 / float(STEPS);
    float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))), light = 0.0, fade = 1.0, whole = 0.0;
    for (int i = 0; i < STEPS; i++) {
        vec2 at = place + way * (float(i) + noise);
        light += fade * (all(equal(clamp(at, 0.0, 1.0), at)) ? textureLod(picture, at, 0.0).a : 0.0);
        whole += fade;
        fade *= 0.96;
    }
    vec2 away = (place - sun_at.xy) * vec2(sun_at.w, 1.0);
    result = vec4(textureLod(picture, place, 0.0).rgb, light / whole * exp(-dot(away, away) * 1.6));
}
