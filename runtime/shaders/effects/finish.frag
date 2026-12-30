#version 450
#extension GL_GOOGLE_include_directive : require

layout(set = 2, binding = 0) uniform sampler2D picture;
layout(set = 2, binding = 1) uniform sampler2D glowing;
layout(set = 2, binding = 2) uniform sampler2D average;
layout(set = 2, binding = 3) uniform sampler2D rays;
layout(set = 2, binding = 4) uniform sampler2D depth_map;

#include "../parts/finish.glsl"

layout(location = 0) in vec2 place;

layout(location = 0) out vec4 result;

const float AUTUMN = 0.0, WINTER = 1.0, SPRING = 2.0, SUMMER = 3.0, NOSTALGIA = 4.0;

float over(float value, float other, float sharp)
{
    return clamp((value - other) * sharp, 0.0, 1.0);
}

vec3 richer(vec3 color, float amount)
{
    return mix(vec3(dot(color, GRAY)), color, amount);
}

vec3 remembered(vec3 color)
{
    float bright = dot(color, GRAY), green = over(color.g, max(color.r, color.b), 4.0), blue = over(color.b, max(color.r, color.g * 0.94), 4.0), brown = over(color.r, color.b, 3.0) * (1.0 - green);
    color = mix(color, vec3(color.r + color.g * 0.17, color.g * 0.93, color.b * 0.66), green * 0.8);
    color = mix(color, color * vec3(0.66, 0.82, 1.04), blue * 0.9);
    color = mix(color, color * vec3(1.08, 0.99, 0.86), brown * 0.7);
    color = mix(color, color * vec3(1.03, 0.99, 0.875), smoothstep(0.42, 0.95, bright) * (1.0 - blue));
    color *= 1.0 - 0.07 * smoothstep(0.75, 1.0, bright);
    return color * 0.95 + vec3(0.036, 0.032, 0.028);
}

vec3 graded(vec3 color, float kind)
{
    float green = over(color.g, max(color.r, color.b), 4.0), blue = over(color.b, max(color.r, color.g * 0.94), 4.0);
    if (kind == AUTUMN)
        return richer(mix(color, vec3(color.r + color.g * 0.13, color.g * 0.95, color.b * 0.80), green * 0.8), 1.08) * mix(vec3(1.09, 0.99, 0.84), vec3(1.02, 0.98, 0.96), blue);
    if (kind == WINTER)
        return richer(color, 0.84) * vec3(0.93, 0.985, 1.065);
    if (kind == SPRING)
        return richer(pow(color, vec3(0.94)), 1.10) * mix(vec3(1.0, 1.0, 1.0), vec3(0.94, 1.04, 0.98), green) + vec3(0.010, 0.004, 0.010);
    if (kind == SUMMER)
        return richer(pow(color, vec3(0.93)), 1.07) * mix(vec3(1.06, 1.015, 0.89), vec3(0.98, 1.0, 1.02), blue);
    return remembered(color);
}

vec3 grayer(vec3 color, float amount)
{
    float heaven = over(color.b, max(color.r, color.g * 0.94), 3.0), gray = dot(color, GRAY);
    vec3 dull = mix(richer(color, 0.62) * vec3(0.78, 0.81, 0.86), (0.30 + 0.45 * gray) * vec3(0.94, 1.0, 1.06), heaven);
    return mix(color, dull, amount);
}

void main()
{
    vec4 found = texelFetch(picture, ivec2(gl_FragCoord.xy), 0);
    vec3 shown = found.rgb;
    if (lens.z > 0.0) {
        float stored = textureLod(depth_map, place, 0.0).r, deep = stored >= 0.99999 ? 1000.0 : lens.x / (stored - lens.y), blurred = lens.z * smoothstep(26.0, 150.0, deep);
        vec3 soft = vec3(0.0);
        for (int i = 0; i < 12; i++) {
            float turn = float(i) * 2.399963, wide = sqrt((float(i) + 0.5) / 12.0);
            soft += textureLod(picture, place + vec2(cos(turn), sin(turn)) * wide * blurred * 5.0 * texel.xy, 0.0).rgb;
        }
        shown = mix(shown, soft / 12.0, clamp(blurred * 3.0, 0.0, 1.0));
    }
    if (glow.z > 0.0) {
        vec3 beside = (textureLod(picture, place + vec2(texel.x, texel.y) * 0.75, 0.0).rgb + textureLod(picture, place - vec2(texel.x, texel.y) * 0.75, 0.0).rgb + textureLod(picture, place + vec2(texel.x, -texel.y) * 0.75, 0.0).rgb + textureLod(picture, place - vec2(texel.x, -texel.y) * 0.75, 0.0).rgb) * 0.25;
        shown = mix(shown, beside, glow.z);
    }
    if (grade.z > 0.0)
        shown = grayer(shown, grade.z);
    if (glow.x > 0.0) {
        float mean = 0.0;
        for (int i = 0; i < 8; i++)
            mean += textureLod(average, vec2((float(i & 3) + 0.5) * 0.25, (float(i >> 2) + 0.5) * 0.5), 0.0).a * 0.125;
        float heaven = over(shown.b, max(shown.r, shown.g * 0.94), 4.0), white = smoothstep(0.70, 1.0, dot(shown, GRAY));
        vec3 around = textureLod(glowing, place, 0.0).rgb * glow.x * mix(1.0, 0.30, smoothstep(0.34, 0.62, mean)) * (1.0 - 0.6 * heaven) * (1.0 - 0.55 * white);
        shown += around * (1.0 - shown);
    }
    if (sun.z > 0.0)
        shown += sun_color.rgb * textureLod(rays, place, 0.0).r * sun.z * (1.0 - shown);
    if (grade.y > 0.0)
        shown = mix(shown, clamp(graded(shown, grade.x), 0.0, 1.0), grade.y);
    if (glow.w > 0.0) {
        vec2 from = (place - 0.5) * vec2(1.0, 0.92);
        shown *= 1.0 - glow.w * smoothstep(0.30, 0.78, length(from) * 1.18);
    }
    float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5;
    result = vec4(shown + noise / 255.0, found.a);
}
