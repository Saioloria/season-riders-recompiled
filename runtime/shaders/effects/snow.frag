#version 450
#extension GL_GOOGLE_include_directive : require

#define SET 2
#include "../parts/snow.glsl"

layout(set = 2, binding = 4) uniform sampler2DShadow sun_map;

layout(location = 0) in vec3 place;
layout(location = 1) in vec4 looks;

layout(location = 0) out vec4 result;

float sun_on(vec3 at_world)
{
    int parts = int(shadow.x);
    for (int i = 0; i < parts; i++) {
        vec3 at = (sun_space[i] * vec4(at_world, 1.0)).xyz;
        if (max(abs(at.x), abs(at.y)) > 0.93)
            continue;
        vec2 middle = vec2((at.x * 0.5 + 0.5 + float(i)) / shadow.x, 0.5 - at.y * 0.5), wide = vec2(1.0 / shadow.x, 1.0) * shadow.y * shadow.z;
        float reached = 0.0;
        for (int y = -1; y <= 1; y++)
            for (int x = -1; x <= 1; x++)
                reached += textureLod(sun_map, vec3(middle + vec2(x, y) * wide, clamp(at.z - 0.0003, 0.0, 1.0)), 0.0);
        return reached / 9.0;
    }
    return 1.0;
}

void main()
{
    if (looks.x < 0.006)
        discard;
    float far = distance(eye.xyz, place), wide = mix(0.035, 0.12, smoothstep(4.0, 18.0, far));
    float east = thickness_at(place.xz + vec2(wide, 0.0)), west = thickness_at(place.xz - vec2(wide, 0.0)), south = thickness_at(place.xz + vec2(0.0, wide)), north = thickness_at(place.xz - vec2(0.0, wide));
    vec3 normal = normalize(vec3((west - east) * 1.9, 2.0 * wide, (north - south) * 1.9)), to_eye = normalize(eye.xyz - place);
    vec2 pressed = trodden(place.xz);
    vec3 color = textureLod(ground_color, map_at(place.xz), 2.0).rgb;
    float gray = dot(color, vec3(0.3, 0.59, 0.11)), sun = to_sun.w > 0.0 ? mix(0.6, sun_on(place + normal * 0.03), to_sun.w) : 1.0;
    gray = gray / (1.0 + 0.16 * gray * gray);
    color = mix(color / (1.0 + 0.16 * color * color), vec3(gray) * vec3(0.975, 1.0, 1.035), 0.75);
    float light = (0.42 + 0.58 * max(dot(normal, to_sun.xyz), 0.0)) / (0.42 + 0.58 * to_sun.y);
    vec3 shade = mix(vec3(0.50, 0.60, 0.82), vec3(1.0), clamp((light - 0.35) / 0.62, 0.0, 1.0)) * clamp(light, 1.0, 1.13);
    color *= shade * mix(vec3(0.60, 0.69, 0.87), vec3(1.0), sun);
    color *= mix(vec3(1.0), vec3(0.86, 0.91, 0.98), clamp(pressed.y * 0.6 - pressed.x * 0.6, 0.0, 1.0));
    vec2 grain = floor(place.xz * mix(85.0, 40.0, smoothstep(3.0, 14.0, far)));
    float spark = drift_chance(grain), turn = drift_chance(grain + 311.0) * 6.2832, lean = drift_chance(grain + 977.0) * 0.55;
    vec3 facet = normalize(vec3(cos(turn) * lean, 1.0, sin(turn) * lean)), between_both = normalize(to_eye + to_sun.xyz);
    float shine = step(look.w, spark) * pow(max(dot(facet, between_both), 0.0), 90.0) * (0.25 + 0.75 * sun) * (1.0 - smoothstep(9.0, 20.0, far));
    color += vec3(1.0, 1.0, 0.96) * shine * 1.9;
    result = vec4(mix(fog_color.rgb, clamp(color, 0.0, 1.0), looks.w), smoothstep(0.006, 0.03, looks.x));
}
