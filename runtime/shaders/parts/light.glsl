layout(set = 2, binding = 8) uniform sampler2DShadow sun_map;
layout(set = 2, binding = 9) uniform sampler2D shade_map;
layout(set = 2, binding = 10) uniform sampler2D depth_map;
layout(set = 2, binding = 11) uniform sampler2D surface_map;
layout(set = 2, binding = 12) uniform sampler2D track_map;
layout(set = 2, binding = 13) uniform sampler2D ground_depth;
layout(set = 2, binding = 14) uniform sampler2D roof_map;

layout(set = 3, binding = 1) uniform Effects {
    mat4 sun_space[3];
    vec4 reach;
    vec4 to_sun;
    vec4 shadow;
    vec4 light;
    vec4 screen;
    vec4 lens;
    vec4 sky;
    vec4 earth;
    vec4 shown;
    vec4 above;
    vec4 track_place;
    vec4 eye_place;
    vec4 waves_now;
    vec4 lamps[8];
    vec4 lamp_look;
    vec4 mist;
    vec4 rain;
    vec4 roof;
};

#include "roof.glsl"

#include "mist.glsl"

float water_chance(vec2 at)
{
    uvec2 seed = uvec2(ivec2(floor(at)) + 65536);
    uint mixed = seed.x * 1597334673u ^ seed.y * 3812015801u;
    mixed ^= mixed >> 15;
    mixed *= 2246822519u;
    mixed ^= mixed >> 13;
    return float(mixed >> 8) / 16777216.0;
}

#include "rings.glsl"

vec3 looker()
{
    return eye_place.xyz;
}

layout(location = 7) in vec3 normal;
layout(location = 8) in vec4 ambient;
layout(location = 9) in vec4 turned;
layout(location = 10) in vec3 gain;
layout(location = 11) flat in vec3 light_from;

vec4 lit_color;

float from_part(int part, vec3 facing)
{
    float texel = 2.0 * reach[part] * shadow.y, slope = 1.0 - clamp(dot(facing, to_sun.xyz), 0.0, 1.0);
    vec3 from = world + facing * texel * (1.0 + 2.5 * slope) + to_sun.xyz * texel * 1.5, at = (sun_space[part] * vec4(from, 1.0)).xyz;
    vec2 middle = vec2((at.x * 0.5 + 0.5 + float(part)) / shadow.x, 0.5 - at.y * 0.5), wide = vec2(1.0 / shadow.x, 1.0) * shadow.y * shadow.z;
    float reached = 0.0, all = 0.0;
    int across = int(shadow.w);
    for (int y = -across; y <= across; y++)
        for (int x = -across; x <= across; x++) {
            float weight = (shadow.w + 1.0 - abs(float(x))) * (shadow.w + 1.0 - abs(float(y)));
            reached += weight * textureLod(sun_map, vec3(middle + vec2(x, y) * wide, clamp(at.z, 0.0, 1.0)), 0.0);
            all += weight;
        }
    return reached / all;
}

float edge_of(int part)
{
    vec3 at = (sun_space[part] * vec4(world, 1.0)).xyz;
    return max(abs(at.x), abs(at.y));
}

float sun_reaches(vec3 facing)
{
    int parts = int(shadow.x);
    for (int i = 0; i < parts; i++) {
        float edge = edge_of(i), over = smoothstep(0.82, 0.95, edge);
        if (over >= 1.0)
            continue;
        float found = from_part(i, facing);
        if (over <= 0.0)
            return found;
        return mix(found, i + 1 < parts ? from_part(i + 1, facing) : 1.0, over);
    }
    return 1.0;
}

float corners()
{
    vec2 size = vec2(textureSize(shade_map, 0)), at = gl_FragCoord.xy * screen.xy * size - 0.5, part = fract(at);
    ivec2 cell = ivec2(floor(at));
    float here = lens.x / (gl_FragCoord.z - lens.y), sum = 0.0, all = 0.0;
    for (int i = 0; i < 4; i++) {
        ivec2 step_to = ivec2(i & 1, i >> 1), place_at = clamp(cell + step_to, ivec2(0), ivec2(size) - 1);
        float there = lens.x / (texelFetch(depth_map, place_at, 0).r - lens.y);
        float weight = (step_to.x == 1 ? part.x : 1.0 - part.x) * (step_to.y == 1 ? part.y : 1.0 - part.y);
        weight = (weight + 0.001) / (0.01 + abs(there - here) / here);
        sum += weight * texelFetch(shade_map, place_at, 0).r;
        all += weight;
    }
    return sum / all;
}

vec3 map_of_ground(vec3 at)
{
    vec2 on = (at.xz - above.xy) * above.z;
    if (max(abs(on.x), abs(on.y)) > 0.5)
        return vec3(0.5);
    return textureLod(surface_map, vec2(0.5 + on.x, 0.5 - on.y), 0.0).rgb;
}
