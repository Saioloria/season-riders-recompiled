const float NO_ROOF = -100000.0;

float roof_at(vec2 at)
{
    vec2 on = (at - roof.xy) * roof.z;
    if (roof.z <= 0.0 || max(abs(on.x), abs(on.y)) > 0.495)
        return NO_ROOF;
    float deep = textureLod(roof_map, vec2(0.5 + on.x, 0.5 - on.y), 0.0).r;
    return deep >= 1.0 ? NO_ROOF : roof.w - (deep - 0.5) * 240.0;
}
