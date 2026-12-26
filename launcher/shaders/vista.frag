in vec2 uv;
out vec4 color;

uniform sampler2D picture0, picture1, depth0, depth1, riderColor, riderShape;
uniform vec3 place0, place1, air0, air1, sun0, sun1, jacket;
uniform vec4 season0, season1, ride;
uniform float time, wipe, riderLod, riderDepth, riderSide, outside;

float distanceAt(sampler2D depth, vec2 at)
{
    return 2.0 * (exp2(texture(depth, at).r * 11.5513) - 1.0);
}

vec3 rider(vec3 behind, vec2 at, vec4 season, vec3 sun, vec3 haze, float scene)
{
    vec2 size = vec2(ride.z, ride.z * (405.0 / 630.0) * (16.0 / 9.0));
    vec2 p = (at - ride.xy) / size + vec2(0.5, 0.925);
    float shadow = exp(-pow((p.x - 0.52) / 0.26, 2.0) - pow((p.y - 0.925) / 0.022, 2.0)) * step(riderDepth, scene);
    behind *= 1.0 - 0.45 * shadow;
    if (p.x <= 0.01 || p.x >= 0.99 || p.y <= 0.01 || p.y >= 0.99 || scene < riderDepth)
        return behind;
    vec2 cell = vec2(mod(ride.w, 4.0), floor(ride.w / 4.0));
    vec2 from = (cell + p) / vec2(4.0, 3.0);
    vec4 skin = textureLod(riderColor, from, riderLod);
    vec3 shape = textureLod(riderShape, from, riderLod).rgb;
    vec3 n = vec3(shape.xy * 2.0 - 1.0, 0.0);
    n.z = sqrt(max(1.0 - dot(n.xy, n.xy), 0.0));
    vec3 c = mix(pow(skin.rgb, vec3(2.2)), jacket, shape.b);
    float side = sign(season.y);
    float top = clamp(0.5 - 0.5 * n.y, 0.0, 1.0);
    float rim = pow(1.0 - n.z, 1.6) * clamp(dot(n.xy, normalize(vec2(side, -0.9))) + 0.25, 0.0, 1.0);
    float front = clamp(dot(n, normalize(vec3(side * 0.7, -0.6, 0.5))), 0.0, 1.0);
    vec3 lit = c * (haze * (0.22 + 1.15 * top) + sun * front * 0.34) + sun * rim * (0.16 + c * 1.5);
    float grass = smoothstep(0.945, 0.885, p.y + grain(vec2(at.x * 900.0, 1.0)) * 0.045);
    lit = mix(lit, haze, 1.0 - exp(-riderDepth * season.x * 1.4));
    return mix(behind, lit, skin.a * grass);
}

vec3 landscape(sampler2D picture, sampler2D depth, vec4 season, vec3 air, vec3 sun, vec2 at, float with_rider)
{
    vec2 u = clamp(at, vec2(0.001), vec2(0.999));
    float far = distanceAt(depth, u);
    if (season.w != 1.0)
        u.x += (sin(time * 1.9 + u.x * 70.0 + far * 0.9) + 0.6 * sin(time * 3.1 + u.x * 160.0)) * 0.0005 *
               smoothstep(48.0, 6.0, far) * smoothstep(0.45, 0.75, u.y);
    vec3 c = decode(texture(picture, u).rgb);
    vec2 p = (u - 0.5) * vec2(1.0, 0.5625) / 0.77778;
    float sky = smoothstep(5700.0, 5950.0, far), height = degrees(atan(-p.y)) + 4.5, turn = degrees(atan(p.x)) - season.y;
    float glow = exp(-(turn * turn + (height - 9.0) * (height - 9.0)) / 512.0);
    float drift = clouds(vec2(p.x * 5.0 + time * 0.012, p.y * 16.0 - time * 0.004));
    float low = clamp(exp(-max(-p.y * far + 3.0, -30.0) / 70.0), 0.0, 2.2);
    float fog = 1.0 - exp(-far * season.x * low * (0.62 + 0.85 * drift));
    fog = mix(fog, clamp(0.55 - height / 28.0, 0.0, 1.0) * 0.6, sky);
    vec3 haze = air * 0.55 + sun * glow * 1.6;
    c = mix(c, haze, fog) + sun * glow * 0.12;
    if (with_rider > 0.5)
        c = rider(c, u, season, sun, haze, far);
    return c * season.z;
}

void main()
{
    vec3 c = landscape(picture0, depth0, season0, air0, sun0, (uv - place0.xy) / place0.z, 1.0 - riderSide);
    if (wipe > 0.0) {
        vec3 next = landscape(picture1, depth1, season1, air1, sun1, (uv - place1.xy) / place1.z, riderSide);
        float edge = wipe * 1.3 - 0.15 + (clouds(uv * vec2(14.0, 9.0)) - 0.5) * 0.11;
        float x = (uv.x - 0.50) / 0.32;
        c = mix(c, next, smoothstep(edge + 0.03, edge - 0.03, x));
        c += (sun0 + sun1) * 0.25 * exp(-pow((x - edge) / 0.035, 2.0));
    }
    vec3 night = vec3(0.006, 0.010, 0.020) * (1.0 + 0.8 * clouds(uv * vec2(9.0, 14.0) + time * 0.02)) * (1.3 - uv.y);
    color = vec4(mix(night, c, outside), 1.0);
}
