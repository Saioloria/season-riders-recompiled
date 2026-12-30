#version 450

layout(set = 3, binding = 0) uniform Air {
    vec4 color;
    vec4 look;
};

layout(location = 0) in vec2 place;
layout(location = 1) in vec4 looks;

layout(location = 0) out vec4 result;

const float PETAL = 1.0, SEED = 2.0, DROP = 4.0, SPLASH = 5.0;

void main()
{
    float from = length(place), edge = 1.0 - smoothstep(0.25, 1.0, from);
    vec3 shown = color.rgb;
    if (look.x == PETAL) {
        edge = 1.0 - smoothstep(0.8, 1.0, length(vec2(place.x, place.y * (1.25 + 0.35 * place.x))));
        shown = mix(color.rgb, vec3(1.0, 0.98, 0.96), looks.x * 0.8) * (0.92 + 0.08 * place.x);
    } else if (look.x == SEED) {
        vec2 crown = place - vec2(0.0, 0.25);
        float out_of = length(crown), turn = atan(crown.y, crown.x), hairs = 0.35 + 0.65 * smoothstep(0.35, 0.9, abs(cos(turn * 5.0)));
        float fluff = (1.0 - smoothstep(0.5, 0.72, out_of)) * hairs * 0.75, stem = (1.0 - smoothstep(0.02, 0.09, abs(place.x))) * step(place.y, 0.25) * step(-0.85, place.y);
        edge = max(fluff, stem * 0.8);
        shown = mix(color.rgb, vec3(0.62, 0.55, 0.38), stem * step(place.y, -0.45));
    }
    if (look.x == DROP)
        edge = (1.0 - abs(place.x)) * (1.0 - place.y * place.y);
    else if (look.x == SPLASH)
        edge = smoothstep(0.35, 0.05, abs(length(vec2(place.x, place.y * 0.5 + 0.5)) - 0.55)) * (1.0 - place.y) * 0.5;
    result = vec4(shown, clamp(color.a * edge, 0.0, 1.0) * looks.w);
    if (result.a < 0.004)
        discard;
}
