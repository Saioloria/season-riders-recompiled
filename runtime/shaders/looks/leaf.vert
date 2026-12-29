#version 450
#extension GL_GOOGLE_include_directive : require

#include "../parts/wind.glsl"

const int CROWNS = 24;

layout(set = 0, binding = 0) uniform sampler2D ground_depth;
layout(set = 0, binding = 1) uniform sampler2D ground_kind;

layout(set = 1, binding = 0) uniform Leaves {
    mat4 to_clip;
    vec4 eye;
    vec4 map_place;
    vec4 sun;
    vec4 look;
    vec4 crowns[CROWNS];
    vec4 colors[CROWNS];
};

layout(location = 0) out vec2 out_place;
layout(location = 1) out vec4 out_color;
layout(location = 2) flat out vec3 out_world;

vec4 chances(float number)
{
    return fract(sin(vec4(number, number + 0.37, number + 0.71, number + 0.13) * 12.9898) * 43758.5453);
}

void main()
{
    const vec2 corners[6] = vec2[](vec2(-1, -1), vec2(1, -1), vec2(-1, 1), vec2(-1, 1), vec2(1, -1), vec2(1, 1));
    int count = int(look.x), tree = gl_InstanceIndex % count;
    bool lying = look.z > 0.5;
    vec4 crown = crowns[tree];
    float own = float(gl_InstanceIndex / count) + 1.0 + fract(crown.x * 0.731 + crown.z * 0.377) * 50.0, seconds = look.y, path = crown.w * 1.1 + 5.0;
    float turn = seconds * (0.75 + 0.3 * fract(own * 0.618)) / path + fract(own * 0.381), part = fract(turn);
    vec4 a = chances(lying ? own : own + mod(floor(turn), 97.0) * 3.1), b = chances(own + 7.7);
    vec2 corner = corners[gl_VertexIndex];
    vec3 middle, across, along;
    float shown = 1.0, size = mix(0.045, 0.075, b.x);
    gl_Position = vec4(0.0, 0.0, 2.0, 1.0);
    out_place = corner;
    out_color = vec4(0.0);
    out_world = vec3(0.0);
    vec2 beside = vec2(cos(a.y * 6.2832), sin(a.y * 6.2832)) * crown.w * sqrt(a.x);
    if (lying) {
        middle.xz = crown.xz + beside * 0.85;
        vec2 from = (middle.xz - map_place.xy) * map_place.z, at = vec2(0.5 + from.x, 0.5 - from.y);
        float deep = textureLod(ground_depth, at, 0.0).r;
        if (max(abs(from.x), abs(from.y)) > 0.49 || deep >= 1.0)
            return;
        middle.y = eye.y - (deep - 0.5) * map_place.w;
        if (middle.y < look.w + 0.05)
            return;
        middle.y += 0.02 + 0.16 * a.w * textureLod(ground_kind, at, 0.0).r;
        float yaw = a.z * 6.2832;
        across = vec3(cos(yaw), (b.y - 0.5) * 0.7, sin(yaw));
        along = vec3(-sin(yaw), (b.z - 0.5) * 0.7, cos(yaw));
        shown = 1.0 - smoothstep(26.0, 34.0, distance(eye.xz, middle.xz));
        size *= step(0.05, shown * colors[tree].w) * (0.6 + 0.4 * shown) * step(a.x * 0.7 + a.w * 0.3, colors[tree].w * 1.2);
    } else {
        middle = crown.xyz + vec3(beside.x * 0.6, (a.z - 0.4) * crown.w * 0.6 - part * path, beside.y * 0.6);
        middle.xz += WIND_WAY * part * path * 0.3 + vec2(sin(seconds * 1.7 + a.w * 6.28), cos(seconds * 1.3 + a.z * 6.28)) * 0.4 * part;
        float yaw = seconds * (1.2 + 2.0 * b.y) + own, roll = seconds * (0.8 + 2.4 * b.z) + own * 2.0;
        across = vec3(cos(yaw), 0.4 * sin(roll), sin(yaw));
        along = vec3(-sin(yaw) * cos(roll), sin(roll), cos(yaw) * cos(roll));
        shown = smoothstep(0.0, 0.08, part) * (1.0 - smoothstep(0.92, 1.0, part)) * (1.0 - smoothstep(30.0, 44.0, distance(eye.xyz, middle))) * colors[tree].w;
    }
    vec3 facing = normalize(cross(along, across));
    float light = 0.62 + 0.38 * abs(dot(facing, sun.xyz));
    vec3 color = colors[tree].rgb * mix(vec3(0.72, 0.62, 0.5), vec3(1.25, 1.12, 0.9), b.w);
    out_color = vec4(clamp(color * light, 0.0, 1.0), shown);
    out_world = middle;
    gl_Position = to_clip * vec4(middle + (across * corner.x + along * corner.y) * size, 1.0);
}
