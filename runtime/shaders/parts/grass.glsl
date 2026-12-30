#include "wind.glsl"

layout(set = 0, binding = 0) uniform sampler2D ground_color;
layout(set = 0, binding = 1) uniform sampler2D surface_map;
layout(set = 0, binding = 2) uniform sampler2D ground_depth;
layout(set = 0, binding = 3) uniform sampler2DShadow sun_map;
layout(set = 0, binding = 4) uniform sampler2D track_map;

layout(set = 1, binding = 0) uniform Grass {
    mat4 to_clip;
    mat4 sun_space[3];
    vec4 map_place;
    vec4 eye;
    vec4 tile;
    vec4 look;
    vec4 season;
    vec4 fog;
    vec4 to_sun;
    vec4 shadow;
    vec4 breeze;
    vec4 track_place;
    vec4 mist;
};

layout(location = 0) out vec4 out_color;
layout(location = 1) out vec2 out_picture;

vec4 chance(vec2 at, float number)
{
    uvec3 seed = uvec3(ivec3(ivec2(floor(at)), int(number)) + 65536);
    uvec4 mixed = uvec4(seed.x * 1597334673u ^ seed.y * 3812015801u ^ seed.z * 2798796415u) * uvec4(1u, 1664525u, 22695477u, 134775813u) + uvec4(1013904223u, 2531011u, 1u, 12345u);
    mixed ^= mixed >> 15;
    mixed *= 2246822519u;
    mixed ^= mixed >> 13;
    return vec4(mixed >> 8) / 16777216.0;
}

vec2 map_at(vec2 place)
{
    vec2 at = (place - map_place.xy) * map_place.z;
    return vec2(0.5 + at.x, 0.5 - at.y);
}

float height_at(vec2 place)
{
    vec2 size = vec2(textureSize(ground_depth, 0)), at = map_at(place) * size - 0.5, part = fract(at);
    ivec2 cell = ivec2(floor(at)), last = ivec2(size) - 1;
    vec4 deep = vec4(texelFetch(ground_depth, clamp(cell, ivec2(0), last), 0).r, texelFetch(ground_depth, clamp(cell + ivec2(1, 0), ivec2(0), last), 0).r,
                     texelFetch(ground_depth, clamp(cell + ivec2(0, 1), ivec2(0), last), 0).r, texelFetch(ground_depth, clamp(cell + ivec2(1, 1), ivec2(0), last), 0).r);
    float nearest = min(min(deep.x, deep.y), min(deep.z, deep.w));
    deep = mix(deep, vec4(nearest), greaterThanEqual(deep, vec4(1.0)));
    return look.z - (mix(mix(deep.x, deep.y, part.x), mix(deep.z, deep.w, part.x), part.y) - 0.5) * map_place.w;
}

float to_wind(float gust, vec2 root, float luck)
{
    return breeze.x * (0.10 + 0.75 * gust * gust + 0.07 * sin(look.w * (2.6 + 1.4 * luck) + luck * 6.28 + dot(root, vec2(0.8, 0.6))));
}

float pressed_at(vec2 root)
{
    vec2 aside = abs(root - track_place.xy) / max(track_place.z, 1.0);
    return track_place.w > 0.0 && max(aside.x, aside.y) < 0.42 ? textureLod(track_map, root / track_place.z, 0.0).g : 0.0;
}

float grows_at(vec2 root, float luck)
{
    vec2 at = map_at(root);
    if (max(abs(at.x - 0.5), abs(at.y - 0.5)) > 0.495 || textureLod(ground_depth, at, 0.0).r >= 1.0)
        return 0.0;
    vec4 here = textureLod(surface_map, at, 0.0);
    return smoothstep(0.45, 0.8, here.r * (1.0 - here.b) + (luck - 0.5) * 0.2);
}

vec3 sun_on(vec3 place)
{
    if (to_sun.w <= 0.0)
        return vec3(1.0);
    int parts = int(shadow.x);
    for (int i = 0; i < parts; i++) {
        vec3 at = (sun_space[i] * vec4(place + vec3(0.0, 0.12, 0.0), 1.0)).xyz;
        if (max(abs(at.x), abs(at.y)) > 0.95)
            continue;
        vec2 on = vec2((at.x * 0.5 + 0.5 + float(i)) / shadow.x, 0.5 - at.y * 0.5);
        return mix(vec3(0.60, 0.64, 0.72), vec3(1.0), mix(0.6, textureLod(sun_map, vec3(on, clamp(at.z - 0.0004, 0.0, 1.0)), 0.0), to_sun.w));
    }
    return vec3(1.0);
}

#include "mist.glsl"

vec4 finished(vec3 color, vec3 place, vec4 on_screen)
{
    float distant = fog.z > 0.0 ? distance(eye.xyz, place) : on_screen.w;
    return vec4(color, (fog.w > 0.0 ? clamp((fog.y - distant) / (fog.y - fog.x), 0.0, 1.0) : 1.0) * (1.0 - mist_before(place, eye.xyz, mist)));
}
