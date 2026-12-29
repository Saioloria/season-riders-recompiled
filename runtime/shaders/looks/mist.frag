#version 450

layout(set = 2, binding = 0) uniform sampler2D depth_map;

layout(set = 3, binding = 0) uniform Mist {
    vec4 lens;
    vec4 right;
    vec4 up;
    vec4 ahead;
    vec4 eye;
    vec4 color;
    vec4 low;
};

layout(location = 0) in vec2 place;

layout(location = 0) out vec4 result;

float chance(vec2 at)
{
    return fract(sin(mod(dot(at, vec2(127.1, 311.7)), 6283.1853)) * 43758.5453);
}

float grain(vec2 at)
{
    vec2 cell = mod(floor(at), 512.0), part = fract(at);
    part = part * part * (3.0 - 2.0 * part);
    return mix(mix(chance(cell), chance(mod(cell + vec2(1.0, 0.0), 512.0)), part.x), mix(chance(mod(cell + vec2(0.0, 1.0), 512.0)), chance(mod(cell + 1.0, 512.0)), part.x), part.y);
}

float below(float height)
{
    return height < 0.0 ? height : 1.0 - exp(-height);
}

void main()
{
    const float START = 7.0, FURTHEST = 420.0;
    vec2 at = place * vec2(textureSize(depth_map, 0)) - 0.5, part = fract(at);
    vec4 four = textureGather(depth_map, (floor(at) + 1.0) / vec2(textureSize(depth_map, 0)));
    float stored = mix(mix(four.w, four.z, part.x), mix(four.x, four.y, part.x), part.y), deep = stored >= 1.0 ? FURTHEST : min(lens.x / (stored - lens.y), FURTHEST);
    vec3 way = ahead.xyz + right.xyz * (place.x * 2.0 - 1.0) / lens.z + up.xyz * (1.0 - place.y * 2.0) / lens.w;
    float slant = length(way), far = deep * slant, mist = 0.0;
    float haze = color.a * smoothstep(70.0, FURTHEST, far) * (1.0 - smoothstep(0.03, 0.24, way.y / slant));
    if (low.x > 0.0 && far > START) {
        vec3 to = way / slant;
        far = to.y < 0.0 && eye.y > low.y ? min(far, max((low.y - eye.y) / to.y, START)) : far;
        float from = (eye.y + to.y * START - low.y) / low.z, end = (eye.y + to.y * far - low.y) / low.z, step_up = end - from;
        float mean = abs(step_up) < 0.01 ? exp(-max(from, 0.0)) : (below(end) - below(from)) / step_up;
        vec2 on = eye.xz + to.xz * min(far, 90.0) + eye.w * vec2(0.5, 0.35);
        mist = min(1.0 - exp(-low.x * mean * (far - START) * (0.45 + 1.1 * grain(on * 0.045) * (0.6 + 0.8 * grain(on * 0.16 + 9.0)))), low.w);
    }
    float shown = 1.0 - (1.0 - haze) * (1.0 - mist);
    if (shown < 0.004)
        discard;
    result = vec4(mix(color.rgb, vec3(1.0), 0.25 * mist / shown), shown);
}
