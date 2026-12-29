float leaf_edge(vec2 place)
{
    return 0.6 * (1.0 - place.x * place.x) * (1.0 + 0.3 * place.x) + 0.05 * sin(place.x * 21.0) - abs(place.y);
}

vec3 leaf_color(vec3 color, vec2 place)
{
    return color * (1.0 - 0.3 * (1.0 - smoothstep(0.02, 0.1, abs(place.y))) + 0.12 * place.x);
}
