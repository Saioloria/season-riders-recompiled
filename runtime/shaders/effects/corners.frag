#version 450

layout(set = 2, binding = 0) uniform sampler2D depth_map;

layout(set = 3, binding = 0) uniform Corners {
    vec4 lens;
    vec4 size;
    vec4 way;
};

layout(location = 0) in vec2 place;

layout(location = 0) out float result;

const float RADIUS = 1.5, FAR = 120.0, STRENGTH = 2.6;

float depth_at(vec2 at)
{
    return lens.x / (textureLod(depth_map, at, 0.0).r - lens.y);
}

vec3 point_at(vec2 at, float deep)
{
    return vec3((at.x * 2.0 - 1.0) / lens.z, (1.0 - at.y * 2.0) / lens.w, 1.0) * deep;
}

vec3 facing(vec2 at, vec3 here)
{
    vec2 right = vec2(size.x, 0.0), down = vec2(0.0, size.y);
    vec3 a = point_at(at + right, depth_at(at + right)) - here, b = here - point_at(at - right, depth_at(at - right));
    vec3 c = point_at(at + down, depth_at(at + down)) - here, d = here - point_at(at - down, depth_at(at - down));
    vec3 found = normalize(cross(abs(a.z) < abs(b.z) ? a : b, abs(c.z) < abs(d.z) ? c : d));
    return dot(found, here) > 0.0 ? -found : found;
}

void main()
{
    float deep = depth_at(place);
    result = 1.0;
    if (deep > FAR)
        return;
    vec3 here = point_at(place, deep), normal = facing(place, here);
    ivec2 cell = ivec2(gl_FragCoord.xy) & 3;
    float turn = (float((cell.x * 4 + cell.y * 7 + (cell.x ^ cell.y) * 5) & 15) + 0.5) / 16.0;
    float wide = min(RADIUS * lens.z / deep * 0.5, 0.18), hidden = 0.0;
    int count = int(size.z);
    for (int i = 0; i < count; i++) {
        float part = (float(i) + turn) / float(count), angle = (float(i) * 2.399963 + turn * 6.2831853);
        vec2 at = place + vec2(cos(angle), sin(angle) * size.y / size.x) * part * wide;
        vec3 way_to = point_at(at, depth_at(at)) - here;
        float square = dot(way_to, way_to), near = max(1.0 - square / (RADIUS * RADIUS), 0.0);
        hidden += near * near * max(dot(way_to, normal) - 0.004 * deep - 0.02, 0.0) / (sqrt(square) + 0.05);
    }
    float open = clamp(1.0 - STRENGTH * hidden / float(count), 0.0, 1.0);
    result = mix(open, 1.0, smoothstep(FAR * 0.5, FAR, deep));
}
