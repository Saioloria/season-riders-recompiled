#version 450

layout(set = 1, binding = 0) uniform Air {
    mat4 to_clip;
    vec4 eye;
    vec4 right;
    vec4 up;
    vec4 box;
    vec4 fall;
    vec4 shape;
};

layout(location = 0) out vec2 out_place;
layout(location = 1) out vec4 out_look;
layout(location = 2) flat out vec3 out_world;

const float PETAL = 2.0, FIREFLY = 3.0;

float hash(float number)
{
    return fract(sin(number * 12.9898) * 43758.5453);
}

void main()
{
    const vec2 corners[6] = vec2[](vec2(-1, -1), vec2(1, -1), vec2(-1, 1), vec2(-1, 1), vec2(1, -1), vec2(1, 1));
    float own = float(gl_InstanceIndex) + 1.0, time = fall.w;
    vec4 chance = vec4(hash(own), hash(own + 0.37), hash(own + 0.71), hash(own + 0.13));
    vec2 corner = corners[gl_VertexIndex];
    vec3 start = chance.xyz * box.xyz + fall.xyz * time * (0.7 + 0.6 * chance.w);
    start.xz += vec2(sin(time * (0.6 + chance.x) + own), cos(time * (0.5 + chance.y) + own)) * shape.y;
    vec3 middle = eye.xyz + mod(start - eye.xyz, box.xyz) - box.xyz * 0.5, across = right.xyz, along = up.xyz;
    float shown = 1.0;
    if (shape.z == PETAL) {
        float turn = time * (1.4 + 2.0 * chance.y) + own, roll = time * (0.9 + 1.3 * chance.x) + own * 2.0;
        across = vec3(cos(turn), 0.35 * sin(roll), sin(turn));
        along = vec3(-sin(turn) * cos(roll), sin(roll), cos(turn) * cos(roll)) * 0.7;
    }
    if (shape.z == FIREFLY) {
        middle.y = shape.w + 0.9 + 2.6 * chance.y + 0.3 * sin(time * (0.5 + chance.z) + own);
        shown = pow(max(sin(time * (0.7 + 0.9 * chance.w) + own * 2.4), 0.0), 3.0);
    }
    vec3 away = abs(middle - eye.xyz) / (box.xyz * 0.5);
    float near = length(middle - eye.xyz), size = shape.x * (0.55 + 0.9 * chance.z), edge = max(away.x, away.z);
    edge = shape.z == FIREFLY ? edge : max(edge, away.y);
    out_look = vec4(chance.xyz, shown * smoothstep(0.35, 1.2, near) * (1.0 - smoothstep(0.75, 1.0, edge)));
    out_place = corner;
    out_world = middle;
    gl_Position = to_clip * vec4(middle + (across * corner.x + along * corner.y) * size, 1.0);
}
