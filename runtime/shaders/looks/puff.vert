#version 450
#extension GL_GOOGLE_include_directive : require

#include "../parts/wind.glsl"

const int PUFFS = 96;
const float DUST = 1.0, WISP = 2.0, LITTER = 3.0;

layout(set = 0, binding = 0) uniform sampler2D ground_color;
layout(set = 0, binding = 1) uniform sampler2D ground_kind;

layout(set = 1, binding = 0) uniform Puffs {
    mat4 to_clip;
    vec4 eye;
    vec4 right;
    vec4 up;
    vec4 map_place;
    vec4 places[PUFFS];
    vec4 looks[PUFFS];
};

layout(location = 0) out vec3 out_place;
layout(location = 1) out vec4 out_color;
layout(location = 2) flat out vec4 out_world;

void main()
{
    const vec2 corners[6] = vec2[](vec2(-1, -1), vec2(1, -1), vec2(-1, 1), vec2(-1, 1), vec2(1, -1), vec2(1, 1));
    vec4 place = places[gl_InstanceIndex], look = looks[gl_InstanceIndex];
    vec2 corner = corners[gl_VertexIndex];
    float kind = floor(look.w), number = float(gl_InstanceIndex), shown = fract(look.w);
    vec3 across = right.xyz, along = up.xyz, color = look.rgb;
    if (kind == DUST) {
        vec2 from = (place.xz - map_place.xy) * map_place.z, at = vec2(0.5 + from.x, 0.5 - from.y);
        color *= mix(textureLod(ground_color, at, 0.0).rgb, vec3(1.0), 0.5);
        shown *= 1.0 - smoothstep(0.2, 0.6, textureLod(ground_kind, at, 0.0).r);
    } else if (kind == WISP) {
        across = vec3(WIND_WAY.x, 0.0, WIND_WAY.y) * 3.2;
        along = vec3(0.0, 0.28, 0.0) + up.xyz * 0.12;
    } else if (kind == LITTER) {
        float yaw = place.x * 9.0 + place.y * 11.0 + number, roll = place.z * 8.0 + place.y * 13.0 + number * 2.0;
        across = vec3(cos(yaw), 0.4 * sin(roll), sin(yaw));
        along = vec3(-sin(yaw) * cos(roll), sin(roll), cos(yaw) * cos(roll));
    } else {
        float turn = number * 2.4;
        across = right.xyz * cos(turn) + up.xyz * sin(turn);
        along = up.xyz * cos(turn) - right.xyz * sin(turn);
    }
    shown *= smoothstep(0.4, 1.4, distance(eye.xyz, place.xyz));
    gl_Position = to_clip * vec4(place.xyz + (across * corner.x + along * corner.y) * place.w, 1.0);
    out_place = vec3(corner, gl_Position.w);
    out_color = vec4(color, shown);
    out_world = vec4(place.xyz, kind);
}
