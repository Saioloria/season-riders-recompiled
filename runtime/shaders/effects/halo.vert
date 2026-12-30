#version 450

layout(set = 1, binding = 0) uniform Halo {
    mat4 to_clip;
    vec4 right;
    vec4 up;
    vec4 eye;
    vec4 lamps[24];
    vec4 sizes[24];
    vec4 fog;
    vec4 look;
};

layout(location = 0) out vec2 on_halo;
layout(location = 1) out float strength;

void main()
{
    vec4 lamp = lamps[gl_InstanceIndex];
    on_halo = vec2(float(gl_VertexIndex & 1), float(gl_VertexIndex >> 1)) * 2.0 - 1.0;
    vec3 way = normalize(eye.xyz - lamp.xyz);
    float far = distance(eye.xyz, lamp.xyz), wide = sizes[gl_InstanceIndex].x * (1.0 + far * 0.012);
    gl_Position = to_clip * vec4(lamp.xyz + way * 0.8 + (right.xyz * on_halo.x + up.xyz * on_halo.y) * wide, 1.0);
    strength = lamp.w * look.x * (fog.w > 0.0 ? clamp((fog.y - far) / (fog.y - fog.x), 0.0, 1.0) : 1.0);
}
