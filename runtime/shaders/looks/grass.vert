#version 450
#extension GL_GOOGLE_include_directive : require

#include "../parts/wind.glsl"

layout(set = 0, binding = 0) uniform sampler2D ground_color;
layout(set = 0, binding = 1) uniform sampler2D ground_kind;
layout(set = 0, binding = 2) uniform sampler2D ground_depth;
layout(set = 0, binding = 3) uniform sampler2D track_map;

layout(set = 1, binding = 0) uniform Grass {
    mat4 to_clip;
    vec4 map_place;
    vec4 eye;
    vec4 tile;
    vec4 wind;
    vec4 look;
    vec4 track_place;
    vec4 fog;
};

layout(location = 0) out vec4 out_color;

const float BLADES = 5.0, AUTUMN = 1.0, SPRING = 3.0;

vec4 chance(vec2 at, float number)
{
    vec4 seed = vec4(dot(at, vec2(127.1, 311.7)), dot(at, vec2(269.5, 183.3)), dot(at, vec2(419.2, 371.9)), dot(at, vec2(97.3, 157.1))) + number * vec4(12.9898, 78.233, 37.719, 93.989);
    return fract(sin(mod(seed, 6283.1853)) * 43758.5453);
}

float grain(vec2 at)
{
    vec2 cell = mod(floor(at), 512.0), part = fract(at);
    part = part * part * (3.0 - 2.0 * part);
    float a = chance(cell, 0.0).x, b = chance(mod(cell + vec2(1.0, 0.0), 512.0), 0.0).x, c = chance(mod(cell + vec2(0.0, 1.0), 512.0), 0.0).x, d = chance(mod(cell + 1.0, 512.0), 0.0).x;
    return mix(mix(a, b, part.x), mix(c, d, part.x), part.y);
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
    return eye.y - (mix(mix(deep.x, deep.y, part.x), mix(deep.z, deep.w, part.x), part.y) - 0.5) * map_place.w;
}

void main()
{
    gl_Position = vec4(0.0, 0.0, 2.0, 1.0);
    out_color = vec4(0.0);
    float blade = float(gl_InstanceIndex), tuft = floor(blade / BLADES), rank = tuft * BLADES / tile.w;
    vec2 seat = mod(tile.xy / tile.z, 512.0);
    vec4 a = chance(seat, tuft), b = chance(seat + 91.7, blade);
    vec2 away = normalize(b.xy - 0.4999), root = tile.xy + a.xy * tile.z + away * 0.07 * b.z;
    float far = distance(eye.xz, root), keep = max(pow(max(1.0 - far / look.w, 0.0), 1.6), 0.05);
    float grown = clamp((keep - rank) / (0.25 * keep), 0.0, 1.0) * (1.0 - smoothstep(0.72, 1.0, far / look.w));
    if (grown <= 0.02)
        return;
    vec2 at = map_at(root);
    float kind = textureLod(ground_kind, at, 0.0).r;
    grown *= smoothstep(0.4, 0.75, kind + (a.z - 0.5) * 0.25);
    if (grown <= 0.05 || textureLod(ground_depth, at, 0.0).r >= 1.0)
        return;
    float ground = height_at(root);
    vec2 slope = vec2(height_at(root + vec2(0.35, 0.0)) - height_at(root - vec2(0.35, 0.0)), height_at(root + vec2(0.0, 0.35)) - height_at(root - vec2(0.0, 0.35))) / 0.7;
    grown *= 1.0 - smoothstep(0.7, 1.1, length(slope));
    float from_eye = distance(eye.xyz, vec3(root.x, ground, root.y));
    grown *= smoothstep(0.5, 1.7, from_eye) * max(smoothstep(0.3, 0.8, eye.y - ground), smoothstep(5.0, 9.0, from_eye));
    if (grown <= 0.05)
        return;
    vec2 beside = abs(root - track_place.xy) / track_place.z;
    float track = textureLod(track_map, root / track_place.z, 0.0).r * 255.0, pressed = max(beside.x, beside.y) < 0.47 ? clamp((108.0 - track) / 40.0, 0.0, 1.0) : 0.0;
    float clump = grain(root * 0.45), height = mix(0.2, 0.4, b.w) * mix(0.65, 1.3, clump) * grown * mix(1.0, 0.35, pressed);
    bool seeded = look.y != SPRING && b.x > 0.965 && far < 18.0;
    height *= seeded ? 1.35 : 1.0;
    float gust = gust_at(root, wind.x), sway = wind.y * (0.12 + 0.75 * gust * gust) + 0.05 * sin(wind.x * (3.0 + 2.0 * b.y) + b.z * 6.28 + dot(root, wind.zw));
    vec2 lean = away * mix(0.12, 0.5, a.w) + wind.zw * sway + away * 1.3 * pressed;
    float corners = look.z, corner = float(gl_VertexIndex), level = floor(corner * 0.5) / ((corners - 1.0) * 0.5), side = corner == corners - 1.0 ? 0.0 : mod(corner, 2.0) * 2.0 - 1.0;
    vec2 to_eye = normalize(eye.xz - root), across = vec2(-away.y, away.x), facing = vec2(-to_eye.y, to_eye.x);
    across = normalize(facing + across * (dot(facing, across) < 0.0 ? -0.8 : 0.8));
    float wide = mix(0.011, 0.02, b.y) * (1.0 + far * 0.07) * (seeded && level > 0.6 ? 1.0 : 1.0 - pow(level, 1.6));
    vec3 place = vec3(root.x, ground - 0.02, root.y);
    place.xz += lean * height * level * level + across * wide * side;
    place.y += height * level * (1.0 - 0.3 * level * min(dot(lean, lean), 1.5));
    vec3 color = textureLod(ground_color, at, 0.0).rgb;
    float gray = dot(color, vec3(0.3, 0.59, 0.11));
    vec3 fresh = look.y == AUTUMN ? mix(vec3(0.95, 1.18, 0.42), vec3(1.45, 1.2, 0.5), b.x * b.x * b.x) : look.y == SPRING ? vec3(0.85, 1.3, 0.42) : vec3(0.95, 1.22, 0.45);
    color = mix(color, gray * fresh, 0.55 * level + 0.15);
    color *= mix(0.6, 1.5, level) * mix(0.88, 1.12, a.w) * mix(1.0, 0.85, pressed);
    if (seeded && level > 0.6)
        color = gray * vec3(1.5, 1.2, 0.7);
    gl_Position = to_clip * vec4(place, 1.0);
    float distant = fog.z > 0.0 ? distance(eye.xyz, place) : gl_Position.w;
    out_color = vec4(color, fog.w > 0.0 ? clamp((fog.y - distant) / (fog.y - fog.x), 0.0, 1.0) : 1.0);
}
