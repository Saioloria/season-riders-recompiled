#version 450
#extension GL_GOOGLE_include_directive : require

layout(set = 0, binding = 0) uniform sampler2D roof_map;

layout(set = 1, binding = 0) uniform Air {
    mat4 to_clip;
    vec4 eye;
    vec4 right;
    vec4 up;
    vec4 box;
    vec4 fall;
    vec4 look;
    vec4 roof;
};

layout(location = 0) out vec2 out_place;
layout(location = 1) out vec4 out_look;

#include "../parts/chance.glsl"
#include "../parts/roof.glsl"

const float FLAKE = 0.0, PETAL = 1.0, SEED = 2.0, POLLEN = 3.0, DROP = 4.0, SPLASH = 5.0;

void main()
{
    vec2 corner = vec2(float(gl_VertexIndex & 1), float(gl_VertexIndex >> 1)) * 2.0 - 1.0;
    float own = float(gl_InstanceIndex) + 1.0, time = eye.w;
    vec4 chance = chances(uint(gl_InstanceIndex));
    vec3 start = chance.xyz * box.xyz + fall.xyz * time * (0.7 + 0.6 * chance.w);
    start.xz += vec2(sin(time * (0.6 + chance.x) + own), cos(time * (0.5 + chance.y) + own)) * fall.w;
    if (look.x == SEED)
        start.y += sin(time * (0.25 + 0.3 * chance.z) + own) * 0.8;
    vec3 middle = eye.xyz + mod(start - eye.xyz, box.xyz) - box.xyz * 0.5, across = right.xyz, along = up.xyz;
    if (look.x == PETAL) {
        float turn = time * (1.4 + 2.0 * chance.y) + own, roll = time * (0.9 + 1.3 * chance.x) + own * 2.0;
        across = vec3(cos(turn), 0.35 * sin(roll), sin(turn));
        along = vec3(-sin(turn) * cos(roll), sin(roll), cos(turn) * cos(roll)) * 0.7;
    } else if (look.x == SEED) {
        float lean = 0.5 * sin(time * (0.5 + chance.x) + own);
        across = right.xyz * cos(lean) + up.xyz * sin(lean);
        along = up.xyz * cos(lean) - right.xyz * sin(lean);
    }
    if (look.x == SPLASH) {
        float turn = time * (3.2 + chance.w) + chance.z * 7.0, part = fract(turn);
        vec4 again = chances(uint(gl_InstanceIndex) + uint(floor(turn)) * 7919u);
        middle.xz = eye.xz + mod(again.xy * box.xz - eye.xz, box.xz) - box.xz * 0.5;
        middle.y = roof_at(middle.xz) + 0.02 + 0.05 * part;
        float wide = box.w * (0.5 + 1.2 * part), distant = distance(middle, eye.xyz);
        out_look = vec4(chance.xyz, (1.0 - part) * smoothstep(0.6, 1.6, distant) * (1.0 - smoothstep(0.35, 0.5, max(abs(middle.x - eye.x) / box.x, abs(middle.z - eye.z) / box.z))));
        out_place = corner;
        gl_Position = middle.y < NO_ROOF * 0.5 ? vec4(0.0, 0.0, 2.0, 1.0) : to_clip * vec4(middle + (right.xyz * corner.x + vec3(0.0, 1.0, 0.0) * (corner.y * 0.5 + 0.5)) * max(wide, distant * look.y), 1.0);
        return;
    }
    vec3 away = abs(middle - eye.xyz) / (box.xyz * 0.5);
    float close = length(middle - eye.xyz), edge = max(max(away.x, away.z), away.y), size = max(box.w * (0.55 + 0.9 * chance.z), close * look.y);
    float shown = smoothstep(0.35, 1.2, close) * (1.0 - smoothstep(0.75, 1.0, edge));
    out_look = vec4(chance.xyz, shown);
    out_place = corner;
    if (look.x == DROP) {
        along = normalize(fall.xyz) * box.w * (0.7 + 0.6 * chance.z);
        across = normalize(cross(along, middle - eye.xyz)) * max(0.0035, close * look.y);
        size = 1.0;
    }
    gl_Position = shown <= 0.0 || middle.y < roof_at(middle.xz) ? vec4(0.0, 0.0, 2.0, 1.0) : to_clip * vec4(middle + (across * corner.x + along * corner.y) * size, 1.0);
}
