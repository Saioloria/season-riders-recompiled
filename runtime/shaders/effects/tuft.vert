#version 450
#extension GL_GOOGLE_include_directive : require

#include "../parts/grass.glsl"

void main()
{
    gl_Position = vec4(0.0, 0.0, 2.0, 1.0);
    out_color = vec4(0.0);
    out_picture = vec2(0.0);
    float tuft = float(gl_InstanceIndex), rank = tuft / tile.w;
    vec2 seat = tile.xy / tile.z;
    vec4 a = chance(seat, tuft + 9000.0), b = chance(seat, tuft + 12000.0);
    vec2 root = tile.xy + a.xy * tile.z;
    float far = distance(eye.xz, root), keep = min(1.6 * (1.0 - far / look.x), 1.0), grown = clamp((keep - rank) / 0.15, 0.0, 1.0);
    if (grown <= 0.02)
        return;
    float wide = mix(0.30, 0.46, b.x);
    grown *= grows_at(root, a.z) * step(0.3, grows_at(root + vec2(wide * 0.6, 0.0), 0.5)) * step(0.3, grows_at(root - vec2(wide * 0.6, 0.0), 0.5)) * step(0.3, grows_at(root + vec2(0.0, wide * 0.6), 0.5)) *
             step(0.3, grows_at(root - vec2(0.0, wide * 0.6), 0.5));
    if (grown <= 0.1)
        return;
    int corner = gl_VertexIndex % 6, leaf = gl_VertexIndex / 6;
    vec2 on = vec2(corner == 1 || corner == 2 || corner == 4 ? 1.0 : 0.0, corner == 2 || corner == 4 || corner == 5 ? 1.0 : 0.0);
    float angle = b.y * 3.1415927 + float(leaf) * 1.0471976;
    vec2 across = vec2(cos(angle), sin(angle)), foot = root + across * (on.x * 2.0 - 1.0) * wide;
    float ground = height_at(foot), from_eye = distance(eye.xyz, vec3(root.x, ground, root.y));
    vec2 slope = vec2(height_at(root + vec2(0.35, 0.0)) - height_at(root - vec2(0.35, 0.0)), height_at(root + vec2(0.0, 0.35)) - height_at(root - vec2(0.0, 0.35))) / 0.7;
    grown *= (1.0 - step(0.9, length(slope))) * smoothstep(0.8, 2.2, from_eye);
    if (grown <= 0.1)
        return;
    float height = mix(0.30, 0.52, b.z) * look.y * grown * mix(1.0, 0.32, pressed_at(root));
    vec2 lean = vec2(b.w - 0.5, a.w - 0.5) * 0.35 + WIND_WAY * to_wind(gust_at(root, look.w), root, b.x) * 0.8;
    vec3 place = vec3(foot.x, ground - 0.03, foot.y);
    place.xz += lean * height * on.y;
    place.y += height * on.y;
    vec3 color = textureLod(ground_color, map_at(root), 0.0).rgb, tip = color * season.rgb;
    color = mix(color * 0.85, tip, on.y) * mix(0.92, 1.1, a.w) * sun_on(vec3(root.x, ground, root.y));
    gl_Position = to_clip * vec4(place, 1.0);
    out_color = finished(color, place, gl_Position);
    out_picture = vec2((on.x + floor(b.w * 4.0)) * 0.25, 1.0 - on.y);
}
