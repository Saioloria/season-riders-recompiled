#version 450
#extension GL_GOOGLE_include_directive : require

#define SET 0
#include "../parts/snow.glsl"

layout(location = 0) out vec3 out_place;
layout(location = 1) out vec4 out_look;

float height_at(vec2 place)
{
    vec2 size = vec2(textureSize(ground_depth, 0)), at = map_at(place) * size - 0.5, part = fract(at);
    ivec2 cell = ivec2(floor(at)), last = ivec2(size) - 1;
    vec4 deep = vec4(texelFetch(ground_depth, clamp(cell, ivec2(0), last), 0).r, texelFetch(ground_depth, clamp(cell + ivec2(1, 0), ivec2(0), last), 0).r,
                     texelFetch(ground_depth, clamp(cell + ivec2(0, 1), ivec2(0), last), 0).r, texelFetch(ground_depth, clamp(cell + ivec2(1, 1), ivec2(0), last), 0).r);
    float nearest = min(min(deep.x, deep.y), min(deep.z, deep.w));
    if (nearest >= 1.0)
        return -1e6;
    deep = mix(deep, vec4(nearest), greaterThanEqual(deep, vec4(1.0)));
    return look.z - (mix(mix(deep.x, deep.y, part.x), mix(deep.z, deep.w, part.x), part.y) - 0.5) * map_place.w;
}

void main()
{
    float across = tile.w, quad = float(gl_InstanceIndex), step_wide = tile.z / across;
    vec2 cell = vec2(mod(quad, across), floor(quad / across)) + vec2(float(gl_VertexIndex & 1), float(gl_VertexIndex >> 1)), place = tile.xy + cell * step_wide;
    float ground = height_at(place), thick = thickness_at(place);
    gl_Position = vec4(0.0, 0.0, 2.0, 1.0);
    out_place = vec3(place.x, ground + thick, place.y);
    out_look = vec4(thick, 0.0, 0.0, 1.0);
    if (ground < -1e5)
        return;
    out_place.y = ground + max(thick, 0.0) - 0.02 * (1.0 - smoothstep(0.0, 0.03, thick));
    gl_Position = to_clip * vec4(out_place, 1.0);
    float distant = fog.z > 0.0 ? distance(eye.xyz, out_place) : gl_Position.w;
    out_look.w = (fog.w > 0.0 ? clamp((fog.y - distant) / (fog.y - fog.x), 0.0, 1.0) : 1.0) * (1.0 - mist_before(out_place, eye.xyz, mist));
}
