#version 450

const int PUFFS = 96;
const float SOFT = 0.0, DUST = 1.0, SNOW = 2.0;

layout(set = 0, binding = 0) uniform sampler2D ground_color;
layout(set = 0, binding = 1) uniform sampler2D ground_surface;

layout(set = 1, binding = 0) uniform Puffs {
    mat4 to_clip;
    vec4 eye;
    vec4 right;
    vec4 up;
    vec4 above;
    vec4 places[PUFFS];
    vec4 looks[PUFFS];
};

layout(location = 0) out vec3 out_place;
layout(location = 1) out vec4 out_color;

void main()
{
    vec2 corner = vec2(float(gl_VertexIndex & 1), float(gl_VertexIndex >> 1)) * 2.0 - 1.0;
    vec4 place = places[gl_InstanceIndex], look = looks[gl_InstanceIndex];
    float kind = floor(look.w), shown = fract(look.w), turn = float(gl_InstanceIndex) * 2.4;
    vec3 color = vec3(0.95, 0.97, 1.0);
    vec2 from = (place.xz - above.xy) * above.z, at = vec2(0.5 + from.x, 0.5 - from.y);
    bool on_map = max(abs(from.x), abs(from.y)) < 0.49;
    vec3 surface = textureLod(ground_surface, at, 0.0).rgb;
    if (kind == DUST) {
        color = mix(textureLod(ground_color, at, 2.0).rgb * 1.12, vec3(0.86, 0.80, 0.70), 0.35);
        shown *= on_map ? smoothstep(0.3, 0.7, surface.g) : 0.0;
    } else if (kind == SNOW) {
        shown *= on_map ? smoothstep(0.2, 0.6, surface.r) : 0.0;
    }
    vec3 across = right.xyz * cos(turn) + up.xyz * sin(turn), along = up.xyz * cos(turn) - right.xyz * sin(turn);
    vec3 middle = place.xyz + (across * corner.x + along * corner.y) * place.w;
    shown *= smoothstep(0.4, 1.4, distance(eye.xyz, place.xyz));
    gl_Position = shown <= 0.0 ? vec4(0.0, 0.0, 2.0, 1.0) : to_clip * vec4(middle, 1.0);
    out_place = vec3(corner, kind == SOFT ? 1.0 : (middle.y - look.x) / 0.16);
    out_color = vec4(color, shown);
}
