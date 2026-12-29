float open_above(vec3 world, mat4 space)
{
    vec3 at = (space * vec4(world, 1.0)).xyz;
    return max(abs(at.x), abs(at.y)) < 1.0 ? textureLod(roof_map, vec3(at.x * 0.5 + 0.5, 0.5 - at.y * 0.5, clamp(at.z, 0.0, 1.0)), 0.0) : 1.0;
}
