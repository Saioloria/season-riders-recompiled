const vec2 WIND_WAY = vec2(0.8, 0.6);

float wind_chance(vec2 at)
{
    return fract(sin(mod(dot(at, vec2(127.1, 311.7)), 6283.1853)) * 43758.5453);
}

float wind_grain(vec2 at)
{
    vec2 cell = mod(floor(at), 512.0), part = fract(at);
    part = part * part * (3.0 - 2.0 * part);
    float a = wind_chance(cell), b = wind_chance(mod(cell + vec2(1.0, 0.0), 512.0)), c = wind_chance(mod(cell + vec2(0.0, 1.0), 512.0)), d = wind_chance(mod(cell + 1.0, 512.0));
    return mix(mix(a, b, part.x), mix(c, d, part.x), part.y);
}

float gust_at(vec2 place, float seconds)
{
    return wind_grain(place * 0.12 - WIND_WAY * seconds * 0.42);
}

const int LEAF = 1;

vec3 swayed(vec3 at, vec3 base, vec4 wind)
{
    int type = int(wind.z + 0.5);
    if (type == 0)
        return at;
    float gust = gust_at(base.xz * 0.5, wind.x), high = max(at.y - base.y, 0.0), turn = wind_chance(floor(base.xz)) * 6.2832;
    float bend = min(pow(high / 9.0, 1.7) * 0.22, 0.5) * (0.35 + 0.9 * gust * gust + 0.3 * sin(wind.x * 0.85 + turn));
    vec3 moved = at;
    moved.xz += WIND_WAY * bend * wind.y;
    if (type == LEAF) {
        vec3 beat = sin(wind.x * vec3(3.1, 4.3, 3.7) + at.yzx * vec3(1.7, 2.1, 1.9) + at.zxy * 1.3 + turn);
        moved += beat * vec3(0.045, 0.03, 0.045) * (0.4 + gust) * wind.y * clamp(high * 0.8 + length(at.xz - base.xz) * 0.3, 0.0, 1.0);
    }
    return moved;
}
