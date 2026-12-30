float mist_chance(vec2 at)
{
    uvec2 seed = uvec2(ivec2(floor(at)) + 65536);
    uint mixed = seed.x * 1597334673u ^ seed.y * 3812015801u;
    mixed ^= mixed >> 15;
    mixed *= 2246822519u;
    mixed ^= mixed >> 13;
    return float(mixed >> 8) / 16777216.0;
}

float mist_grain(vec2 at)
{
    vec2 cell = floor(at), part = fract(at);
    part = part * part * (3.0 - 2.0 * part);
    return mix(mix(mist_chance(cell), mist_chance(cell + vec2(1.0, 0.0)), part.x), mix(mist_chance(cell + vec2(0.0, 1.0)), mist_chance(cell + 1.0), part.x), part.y);
}

float mist_before(vec3 place, vec3 from, vec4 mist)
{
    if (mist.x <= 0.0)
        return 0.0;
    float far = distance(place, from), low = exp(-max(min(place.y, from.y) + 0.35 * abs(place.y - from.y) - mist.y, 0.0) / mist.z);
    vec2 on = place.xz + mist.w * vec2(0.45, 0.3);
    float cloud = 0.45 + 1.1 * mist_grain(on * 0.04) * (0.6 + 0.8 * mist_grain(on * 0.13 + 9.0));
    return mist.x * low * cloud * (1.0 - exp(-max(far - 9.0, 0.0) / 42.0));
}
