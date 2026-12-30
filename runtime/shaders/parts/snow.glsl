layout(set = SET, binding = 0) uniform sampler2D ground_color;
layout(set = SET, binding = 1) uniform sampler2D surface_map;
layout(set = SET, binding = 2) uniform sampler2D ground_depth;
layout(set = SET, binding = 3) uniform sampler2D track_map;

layout(set = SET + 1, binding = 0) uniform Snow {
    mat4 to_clip;
    mat4 sun_space[3];
    vec4 map_place;
    vec4 eye;
    vec4 tile;
    vec4 look;
    vec4 fog;
    vec4 fog_color;
    vec4 to_sun;
    vec4 shadow;
    vec4 reach;
    vec4 track_place;
    vec4 mist;
};

#include "mist.glsl"

vec2 map_at(vec2 place)
{
    vec2 at = (place - map_place.xy) * map_place.z;
    return vec2(0.5 + at.x, 0.5 - at.y);
}

float drift_chance(vec2 at)
{
    uvec2 seed = uvec2(ivec2(floor(at)) + 65536);
    uint mixed = seed.x * 1597334673u ^ seed.y * 3812015801u;
    mixed ^= mixed >> 15;
    mixed *= 2246822519u;
    mixed ^= mixed >> 13;
    return float(mixed >> 8) / 16777216.0;
}

float drift(vec2 at)
{
    vec2 cell = floor(at), part = fract(at);
    part = part * part * part * (part * (part * 6.0 - 15.0) + 10.0);
    return mix(mix(drift_chance(cell), drift_chance(cell + vec2(1.0, 0.0)), part.x), mix(drift_chance(cell + vec2(0.0, 1.0)), drift_chance(cell + 1.0), part.x), part.y);
}

vec2 trodden(vec2 place)
{
    vec2 aside = abs(place - track_place.xy) / max(track_place.z, 1.0);
    if (track_place.w <= 0.0 || max(aside.x, aside.y) > 0.42)
        return vec2(0.0);
    vec2 found = textureLod(track_map, place / track_place.z, 0.0).rg;
    return vec2(found.r * 1.9921875 - 1.0, found.g);
}

float cover_at(vec2 place)
{
    float far = distance(eye.xz, place);
    vec2 at = map_at(place);
    float sum = textureLod(surface_map, at, 0.0).r * 2.0;
    for (int i = 0; i < 8; i++) {
        float angle = float(i) * 0.7853982;
        sum += textureLod(surface_map, at + vec2(cos(angle), sin(angle)) * (i % 2 == 0 ? 0.42 : 0.20) * map_place.z, 0.0).r;
    }
    return smoothstep(0.42, 1.0, sum * 0.1) * (1.0 - smoothstep(0.72, 0.98, far / look.x));
}

float thickness_at(vec2 place)
{
    vec2 pressed = trodden(place);
    float cover = cover_at(place), soft = 0.72 + 0.42 * drift(place * 0.55) + 0.10 * drift(place * 1.9);
    float whole = look.y * soft, left = max(whole * (1.0 - 0.88 * pressed.y), min(whole, 0.022));
    return cover * (left + min(0.035, whole * 0.3) * min(pressed.x, 0.0) * 0.45 + 0.02 * max(pressed.x, 0.0));
}
