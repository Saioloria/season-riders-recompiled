#version 450
#extension GL_GOOGLE_include_directive : require

#include "../parts/grass.glsl"

void main()
{
    gl_Position = vec4(0.0, 0.0, 2.0, 1.0);
    out_color = vec4(0.0);
    out_picture = vec2(0.0);
    float blade = float(gl_InstanceIndex), family = floor(blade / 6.0), rank = blade / tile.w;
    vec2 seat = tile.xy / tile.z;
    vec4 a = chance(seat, family), b = chance(seat, blade + 5000.0);
    float angle = b.x * 6.2831853;
    vec2 away = vec2(cos(angle), sin(angle)), root = tile.xy + a.xy * tile.z + away * 0.16 * b.z;
    float far = distance(eye.xz, root), keep = pow(max(1.0 - far / look.x, 0.0), 1.3);
    float grown = clamp((keep - rank) / 0.12, 0.0, 1.0);
    if (grown <= 0.02)
        return;
    grown *= grows_at(root, a.z);
    if (grown <= 0.05)
        return;
    float ground = height_at(root);
    vec2 slope = vec2(height_at(root + vec2(0.35, 0.0)) - height_at(root - vec2(0.35, 0.0)), height_at(root + vec2(0.0, 0.35)) - height_at(root - vec2(0.0, 0.35))) / 0.7;
    float from_eye = distance(eye.xyz, vec3(root.x, ground, root.y));
    grown *= (1.0 - smoothstep(0.8, 1.2, length(slope))) * smoothstep(0.5, 1.7, from_eye);
    if (grown <= 0.05)
        return;
    float pressed = pressed_at(root), height = mix(0.13, 0.30, b.w) * mix(0.7, 1.25, a.w) * grown * mix(1.0, 0.45, pressed);
    float gust = gust_at(root, look.w);
    vec2 lean = away * mix(0.25, 0.9, b.y) * (1.0 + 1.2 * pressed) + WIND_WAY * to_wind(gust, root, b.z) * (1.0 - pressed);
    float corners = season.w, corner = float(gl_VertexIndex), level = floor(corner * 0.5) / ((corners - 1.0) * 0.5), side = corner == corners - 1.0 ? 0.0 : mod(corner, 2.0) * 2.0 - 1.0;
    vec2 to_eye = normalize(eye.xz - root), across = vec2(-away.y, away.x), flat_on = vec2(-to_eye.y, to_eye.x);
    across = normalize(flat_on + across * (dot(flat_on, across) < 0.0 ? -0.7 : 0.7));
    float wide = mix(0.012, 0.022, b.y) * (1.0 + far * 0.08) * (1.0 - pow(level, 1.5));
    vec3 place = vec3(root.x, ground - 0.02, root.y);
    place.xz += lean * height * level * level + across * wide * side;
    place.y += height * level * (1.0 - 0.35 * level * dot(lean, lean));
    vec3 color = textureLod(ground_color, map_at(root), 0.0).rgb, tip = color * season.rgb;
    color = mix(color * 0.82, tip, level) * mix(0.9, 1.12, a.w) * sun_on(place);
    gl_Position = to_clip * vec4(place, 1.0);
    out_color = finished(color, place, gl_Position);
}
