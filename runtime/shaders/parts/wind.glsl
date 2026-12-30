const vec2 WIND_WAY = vec2(0.8, 0.6);
const int LEAF = 1, STEM = 2, PLANT = 3;

float wind_chance(vec2 at)
{
    uvec2 seed = uvec2(ivec2(floor(at)) + 65536);
    uint mixed = seed.x * 1597334673u ^ seed.y * 3812015801u;
    mixed ^= mixed >> 15;
    mixed *= 2246822519u;
    mixed ^= mixed >> 13;
    return float(mixed >> 8) / 16777216.0;
}

float wind_grain(vec2 at)
{
    vec2 cell = floor(at), part = fract(at);
    part = part * part * (3.0 - 2.0 * part);
    return mix(mix(wind_chance(cell), wind_chance(cell + vec2(1.0, 0.0)), part.x), mix(wind_chance(cell + vec2(0.0, 1.0)), wind_chance(cell + 1.0), part.x), part.y);
}

float gust_at(vec2 place, float seconds)
{
    return wind_grain(place * 0.12 - WIND_WAY * seconds * 0.42);
}

vec3 swayed(vec3 at, vec3 base, float on_picture, vec4 wind)
{
    int type = int(wind.z + 0.5);
    if (type == 0 || wind.y <= 0.0)
        return at;
    vec3 moved = at;
    if (type == PLANT) {
        float gust = gust_at(at.xz, wind.x), high = 1.0 - clamp(on_picture, 0.0, 1.0);
        moved.xz += WIND_WAY * high * wind.y * (0.03 + 0.16 * gust * gust + 0.025 * sin(wind.x * 2.7 + dot(at.xz, vec2(1.9, 2.3))));
        return moved;
    }
    float gust = gust_at(base.xz * 0.5, wind.x), high = max(at.y - base.y, 0.0), turn = wind_chance(base.xz) * 6.2832;
    float bend = min(pow(high / 9.0, 1.7) * 0.22, 0.5) * (0.35 + 0.9 * gust * gust + 0.3 * sin(wind.x * 0.85 + turn));
    moved.xz += WIND_WAY * bend * wind.y;
    if (type == LEAF) {
        vec3 beat = sin(wind.x * vec3(3.1, 4.3, 3.7) + at.yzx * vec3(1.7, 2.1, 1.9) + at.zxy * 1.3 + turn);
        moved += beat * vec3(0.045, 0.03, 0.045) * (0.4 + gust) * wind.y * clamp(high * 0.8 + length(at.xz - base.xz) * 0.3, 0.0, 1.0);
    }
    return moved;
}
