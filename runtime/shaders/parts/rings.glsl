vec2 rings(vec2 at, float seconds)
{
    vec2 slope = vec2(0.0);
    for (int layer = 0; layer < 2; layer++) {
        vec2 on = at * (layer == 0 ? 2.1 : 3.3) + float(layer) * 7.3, cell = floor(on);
        float own = water_chance(cell + float(layer) * 131.0), turn = seconds * (1.1 + 0.6 * own) + own * 9.0, part = fract(turn);
        vec2 middle = vec2(water_chance(cell + floor(turn) * 17.0 + 3.0), water_chance(cell + floor(turn) * 29.0 + 5.0)) * 0.5 + 0.25, from = fract(on) - middle;
        float away = length(from), ring = away - part * 0.42;
        slope += from / max(away, 0.02) * sin(ring * 55.0) * exp(-ring * ring * 420.0) * (1.0 - part);
    }
    return slope;
}
