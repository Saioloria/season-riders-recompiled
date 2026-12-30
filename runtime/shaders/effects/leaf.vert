#version 450
#extension GL_GOOGLE_include_directive : require

#include "../parts/wind.glsl"

const int POINTS = 128;
const float CYCLE = 15.0;

layout(set = 0, binding = 0) uniform sampler2D tree;
layout(set = 0, binding = 1) uniform sampler2D roof_map;

layout(set = 1, binding = 0) uniform Leaves {
    mat4 to_clip;
    vec4 eye;
    vec4 sun;
    vec4 roof;
    vec4 look;
    vec4 places[POINTS];
    vec4 looks[POINTS];
};

layout(location = 0) out vec2 out_place;
layout(location = 1) out vec4 out_color;

#include "../parts/chance.glsl"
#include "../parts/roof.glsl"

vec2 drifted(float seconds, vec4 chance)
{
    return WIND_WAY * look.y * (0.25 + 0.2 * chance.z) * seconds + vec2(sin(seconds * 1.9 + chance.x * 6.2832), cos(seconds * 1.5 + chance.y * 6.2832)) * 0.35 * min(seconds, 1.0);
}

void main()
{
    int count = int(look.x), point = gl_InstanceIndex % count;
    vec4 from = places[point], leaf = looks[point];
    uint seed = uint(from.w) + uint(gl_InstanceIndex / count) * 7919u;
    vec4 own = chances(seed);
    float turns = eye.w / CYCLE + own.x, seconds = fract(turns) * CYCLE;
    vec4 chance = chances(seed + uint(floor(turns)) * 104729u);
    vec2 corner = vec2(float(gl_VertexIndex & 1), float(gl_VertexIndex >> 1)) * 2.0 - 1.0;
    float below = roof_at(from.xz), speed = 0.75 + 0.45 * chance.w;
    gl_Position = vec4(0.0, 0.0, 2.0, 1.0);
    out_place = corner;
    out_color = vec4(0.0);
    if (below > NO_ROOF && from.y - below < 1.3)
        return;
    speed = max(speed, below > NO_ROOF ? (from.y - below) * (0.085 + 0.03 * chance.w) : 0.0);
    below = below > NO_ROOF ? max(roof_at(from.xz + drifted((from.y - below) / speed, chance)), below - 6.0) : from.y - 40.0;
    float lands = max(from.y - below, 0.0) / speed, falling = min(seconds, lands), rests = smoothstep(lands - 0.5, lands, seconds);
    vec3 middle = vec3(from.x, from.y - speed * falling, from.z);
    middle.xz += drifted(falling, chance);
    middle.y = mix(middle.y, below + 0.03, rests);
    float yaw = falling * (1.2 + 2.0 * own.y) + own.w * 6.2832, roll = (falling * (0.8 + 2.4 * own.z) + own.w * 12.0) * (1.0 - rests) + (own.y - 0.5) * 0.5 * rests;
    vec3 across = vec3(cos(yaw), 0.4 * sin(roll), sin(yaw)), along = vec3(-sin(yaw) * cos(roll), sin(roll), cos(yaw) * cos(roll));
    float shown = smoothstep(0.0, 0.5, seconds) * (1.0 - smoothstep(CYCLE - 1.5, CYCLE, seconds)) * (1.0 - smoothstep(look.z * 0.7, look.z, distance(eye.xyz, middle))) * leaf.z;
    vec3 color = textureLod(tree, leaf.xy, max(log2(float(textureSize(tree, 0).x)) - 3.0, 0.0)).rgb;
    color = color / max(max(color.r, max(color.g, color.b)), 0.05) * mix(0.55, 0.95, chance.y) * mix(vec3(1.0), vec3(1.0, 0.86, 0.62), own.z * 0.6);
    float light = 0.68 + 0.32 * abs(dot(normalize(cross(along, across)), sun.xyz));
    out_color = vec4(clamp(color * light, 0.0, 1.0), shown);
    if (shown > 0.01)
        gl_Position = to_clip * vec4(middle + (across * corner.x + along * corner.y) * max(mix(0.09, 0.155, own.y), distance(eye.xyz, middle) * look.w) * (0.5 + 0.5 * shown), 1.0);
}
