#version 450

layout(set = 2, binding = 0) uniform sampler2D depth_map;

layout(set = 3, binding = 0) uniform Trace {
    vec4 lens;
    vec4 size;
    vec4 to_sun;
};

layout(location = 0) in vec2 place;

layout(location = 0) out vec4 result;

const float RADIUS = 1.1, REACH = 0.7, FAR = 140.0;
const int SAMPLES = 14, STEPS = 18;

float depth_at(vec2 at)
{
    return lens.x / (textureLod(depth_map, at, 0.0).r - lens.y);
}

vec3 point_at(vec2 at, float deep)
{
    return vec3((at.x * 2.0 - 1.0) / lens.z, (1.0 - at.y * 2.0) / lens.w, 1.0) * deep;
}

vec2 place_of(vec3 at)
{
    return vec2(at.x * lens.z, -at.y * lens.w) / at.z * 0.5 + 0.5;
}

vec3 facing(vec2 at, vec3 here)
{
    vec2 right = vec2(size.x, 0.0), down = vec2(0.0, size.y);
    vec3 a = point_at(at + right, depth_at(at + right)) - here, b = here - point_at(at - right, depth_at(at - right));
    vec3 c = point_at(at + down, depth_at(at + down)) - here, d = here - point_at(at - down, depth_at(at - down));
    vec3 found = cross(abs(a.z) < abs(b.z) ? a : b, abs(c.z) < abs(d.z) ? c : d);
    found = normalize(found);
    return dot(found, here) > 0.0 ? -found : found;
}

void main()
{
    float deep = depth_at(place);
    result = vec4(1.0);
    if (deep > FAR)
        return;
    vec3 here = point_at(place, deep), normal = facing(place, here);
    ivec2 cell = ivec2(gl_FragCoord.xy) & 3;
    float turn = (float((cell.x * 4 + cell.y * 7 + (cell.x ^ cell.y) * 5) & 15) + 0.5) / 16.0;
    float wide = min(RADIUS * lens.z / deep * 0.5, 0.2), hidden = 0.0;
    for (int i = 0; i < SAMPLES; i++) {
        float part = (float(i) + turn) / float(SAMPLES), angle = part * 6.2831853 * 5.0 + turn * 6.2831853;
        vec2 at = place + vec2(cos(angle), sin(angle) * size.y / size.x) * part * wide;
        vec3 way = point_at(at, depth_at(at)) - here;
        float square = dot(way, way), near = max(1.0 - square / (RADIUS * RADIUS), 0.0);
        hidden += near * near * max(dot(way, normal) - 0.012 * deep * 0.25 - 0.015, 0.0) / (square + 0.02) * 0.32;
    }
    float open = clamp(1.0 - 4.2 * hidden / float(SAMPLES), 0.25, 1.0), light = 1.0;
    if (to_sun.w > 0.0 && dot(normal, to_sun.xyz) > 0.05) {
        vec3 from = here + normal * (0.01 + 0.0025 * deep);
        for (int i = 0; i < STEPS; i++) {
            vec3 at = from + to_sun.xyz * REACH * (float(i) + turn) / float(STEPS);
            vec2 on = place_of(at);
            if (any(lessThan(on, vec2(0.0))) || any(greaterThan(on, vec2(1.0))))
                break;
            float behind = at.z - depth_at(on);
            if (behind > 0.01 + 0.002 * deep && behind < 0.22) {
                light = smoothstep(0.5, 1.0, (float(i) + turn) / float(STEPS));
                break;
            }
        }
    }
    float away = smoothstep(FAR * 0.5, FAR, deep);
    result = vec4(mix(open, 1.0, away), mix(light, 1.0, smoothstep(20.0, 40.0, deep)), 0.0, 1.0);
}
