out vec4 color;

uniform sampler2D mask, art;
uniform vec4 area;
uniform vec3 sky[4], leaf[2], haze, sunColor, rim, sun;
uniform float ridge[10];
uniform vec4 edge, artPlace;
uniform vec2 rimPower;
uniform float height, tone, time, kind, peaks, sway, fog, wake, work, reveal, origin, hasArt, floorInk, panel, span, grey;

float hash(vec2 p) { p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }

float noise(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}

float facet(float x, float s) { float i = floor(x); return mix(hash(vec2(i, s)), hash(vec2(i + 1.0, s)), x - i); }

float torn(float y, float s) { return facet(y / 46.0, 3.0 + s) * 0.62 + facet(y / 15.0, 8.0 + s) * 0.26 + facet(y / 5.0, 1.0 + s) * 0.12; }

float strokes(vec2 p, float seed, float reach)
{
    p.y += p.x * 0.05 + 9.0 * noise(vec2(p.x * 0.006, seed));
    float n = noise(vec2(p.x * 0.0042 + seed, p.y * 0.034)) * 0.62 + noise(vec2(p.x * 0.011 - seed, p.y * 0.095 + seed)) * 0.38;
    n += (noise(vec2(p.x * 0.010, p.y * 0.85)) - 0.5) * 0.10;
    return smoothstep(reach, reach + 0.085, n);
}

float hill(float x) { return ridge[0] + ridge[1] * sin(ridge[2] * x + ridge[3]) + ridge[4] * sin(ridge[5] * x + ridge[6]) + ridge[7] * sin(ridge[8] * x + ridge[9]); }

float far(float x, float f, float seed)
{
    float soft = noise(vec2(x * f, seed)) * 0.7 + noise(vec2(x * f * 2.7, seed + 3.0)) * 0.3;
    float sharp = (1.0 - abs(2.0 * facet(x * f * 1.6, seed) - 1.0)) * 0.62 + facet(x * f * 5.0, seed + 1.0) * 0.28 + facet(x * f * 9.0, seed) * 0.10;
    return mix(soft, sharp, peaks);
}

vec4 flying(vec2 p, float layer)
{
    float size = kind == 1.0 ? 46.0 : kind == 3.0 ? 74.0 : 118.0, scale = 1.0 + layer * 0.55;
    vec2 move = kind == 1.0 ? vec2(-9.0, -34.0) : kind == 3.0 ? vec2(-7.0, 9.0) : vec2(-26.0, -18.0);
    vec2 q = p * scale + move * time * (0.8 + layer * 0.25) + layer * 37.0;
    q.x += 16.0 * sin(q.y * 0.018 + time * 0.5 + layer);
    vec2 cell = floor(q / size), f = fract(q / size) - 0.5;
    float r = hash(cell + layer * 7.0), r2 = hash(cell.yx + layer * 3.0 + 1.0);
    if (r > (kind == 1.0 ? 0.55 : kind == 3.0 ? 0.34 : 0.17))
        return vec4(0.0);
    f -= (vec2(r2, hash(cell + 9.0)) - 0.5) * 0.6;
    float turn = time * (0.7 + r2 * 1.8) + r * 40.0, wide = kind == 1.0 || kind == 3.0 ? 1.0 : max(0.22, abs(cos(turn * 0.8)));
    f = mat2(cos(turn), sin(turn), -sin(turn), cos(turn)) * f * size;
    float radius = kind == 1.0 ? 1.1 + 1.9 * r2 : kind == 3.0 ? 1.2 + r2 : 3.4 + 1.8 * r2;
    float d = kind == 0.0 || kind == 2.0 ? length(f / vec2(radius, radius * 0.52 * wide)) : length(f) / radius;
    float a = kind == 1.0 || kind == 3.0 ? smoothstep(1.0, 0.35, d) : smoothstep(1.0, 0.82, d);
    vec3 c = kind == 1.0 ? vec3(1.0) : kind == 3.0 ? vec3(1.0, 0.86, 0.42) * 1.3 : mix(leaf[0], leaf[1], r2);
    return vec4(c, a * (kind == 3.0 ? 0.55 + 0.45 * sin(turn * 1.7) : 1.0));
}

vec3 night(vec3 c)
{
    float l = dot(c, vec3(0.30, 0.50, 0.20));
    vec3 dim = mix(vec3(0.010, 0.014, 0.030), vec3(0.23, 0.28, 0.40), smoothstep(0.0, 0.85, l));
    return mix(dim, dim * rim / max(dot(rim, vec3(0.30, 0.50, 0.20)), 0.05), 0.20 * tone);
}

vec2 sweep(vec2 s, float start, float takes, float way)
{
    if (work < 0.0)
        return vec2(wake, 0.0);
    float x = way > 0.0 ? s.x : span - s.x, t = (work - start) / takes;
    float tip = t * (span + 300.0) - 150.0 + (noise(vec2(x * 0.020, s.y * 0.34)) - 0.5) * 70.0 + (noise(vec2(x * 0.006, s.y * 0.09)) - 0.5) * 110.0 - x;
    return vec2(smoothstep(0.0, 26.0, tip), exp(-abs(tip - 14.0) / 13.0) * step(0.0, t) * step(t, 1.0));
}

float swirl(vec2 p, float seed)
{
    p += vec2(46.0, 15.0) * (vec2(noise(p * vec2(0.0052, 0.013) + seed), noise(p * vec2(0.0070, 0.017) + seed + 4.0)) - 0.5) * 2.0;
    p.y += p.x * 0.055;
    return noise(vec2(p.x * 0.0052 + seed, p.y * 0.026)) * 0.56 + noise(vec2(p.x * 0.0125 - seed, p.y * 0.062)) * 0.30 + noise(vec2(p.x * 0.027 + seed, p.y * 0.150)) * 0.14;
}

vec3 glowing(vec3 c, vec2 s, float low, float misty)
{
    float m = swirl(s + vec2(time * 2.6, 0.0), 2.0), n = swirl(s * vec2(1.25, 1.4) + vec2(time * 4.0, 300.0), 7.0);
    vec3 body = mix(haze * vec3(0.10, 0.26, 0.32), haze * 0.92, smoothstep(0.26, 0.58, m));
    body = mix(body, mix(haze, vec3(0.78, 1.0, 0.72), 0.52), 0.85 * smoothstep(0.50, 0.76, m * 0.55 + n * 0.45));
    float cover = smoothstep(0.775, 0.955, low + (m - 0.5) * 0.17);
    float wisp = smoothstep(0.54, 0.74, n) * smoothstep(0.70, 0.78, low) * smoothstep(0.90, 0.80, low) * 0.42;
    return mix(c, body, max(cover, wisp) * misty);
}

vec3 painted(vec3 c, vec2 brush) { return mix(night(c), c, brush.x) + mix(c, vec3(1.0), 0.35) * brush.y * 0.30; }

vec3 own(vec2 s)
{
    vec2 u = s / vec2(1280.0, 720.0), local = vec2(s.x - (edge.x - origin), s.y);
    float t = clamp(u.y / 0.80, 0.0, 1.0);
    vec3 c = t < 0.40 ? mix(sky[0], sky[1], smoothstep(0.0, 1.0, t / 0.40)) : t < 0.72 ? mix(sky[1], sky[2], smoothstep(0.0, 1.0, (t - 0.40) / 0.32)) : mix(sky[2], sky[3], smoothstep(0.0, 1.0, (t - 0.72) / 0.28));
    float drift = time * 3.0;
    vec3 lighter = mix(sky[2], sky[3], smoothstep(0.25, 0.9, t)), darker = mix(sky[0], sky[1], smoothstep(0.1, 0.9, t));
    c = mix(c, darker, strokes(s + vec2(drift * 0.7, 40.0), 3.1, 0.60) * 0.50 * smoothstep(1.0, 0.5, t));
    c = mix(c, lighter, strokes(s + vec2(drift, 0.0), 8.7, 0.56) * 0.62 * smoothstep(0.05, 0.45, t));
    c = mix(c, mix(lighter, vec3(1.0), 0.25), strokes(s * vec2(1.0, 1.25) + vec2(drift * 1.5, 230.0), 14.2, 0.67) * 0.55 * smoothstep(0.15, 0.6, t));
    vec2 away = s - sun.xy;
    float reach = length(away);
    c += sunColor * exp(-reach / (150.0 + sun.z * 1.6)) * (kind == 1.0 ? 0.20 : kind == 0.0 ? 0.26 : 0.42);
    if (kind != 2.0) {
        vec3 globe = sunColor * (kind == 3.0 ? 1.0 : 0.80 + 0.13 * smoothstep(0.25, 0.75, noise(mat2(0.8, 0.6, -0.6, 0.8) * away * 0.050 + 4.0)) + 0.07 * noise(mat2(0.5, 0.87, -0.87, 0.5) * away * 0.13));
        float cloud = kind == 0.0 ? 1.0 - 0.85 * strokes(s * vec2(1.0, 1.6) + vec2(drift * 1.2, 77.0), 5.0, 0.60) * smoothstep(-10.0, 30.0, away.y) : 1.0;
        c = mix(c, globe, smoothstep(sun.z + 0.8, sun.z - 0.8, reach) * cloud);
    }
    float band = local.y + 12.0 * noise(vec2(local.x * 0.009, 3.0)) + (noise(vec2(local.x * 0.03, local.y * 0.5)) - 0.5) * 9.0, row = floor(band / 37.0);
    c = painted(c, sweep(local, 0.02 + 0.36 * clamp(1.0 - row * 37.0 / 500.0, 0.0, 1.0) + 0.02 * hash(vec2(row, 5.0)), 0.13, mod(row, 2.0) * 2.0 - 1.0));

    float x = u.x, h1 = 0.655 - (0.10 + 0.17 * peaks) * far(x + 0.31, 2.1, 5.0 + kind), h2 = 0.700 - (0.07 + 0.09 * peaks) * far(x + 0.77, 3.3, 11.0 + kind);
    vec3 f1 = mix(mix(sky[1], sky[2], 0.55), sky[3], 0.18), f2 = mix(mix(sky[0], sky[1], 0.75), sky[2], 0.28);
    c = mix(c, painted(mix(f1, mix(f1, sky[3], 0.55), smoothstep(h1, h1 + 0.16, u.y)), sweep(local, 0.36, 0.15, 1.0)), smoothstep(-0.0009, 0.0009, u.y - h1));
    c = mix(c, painted(mix(f2, mix(f2, haze, 0.65), smoothstep(h2, h2 + 0.13, u.y)), sweep(local, 0.44, 0.15, -1.0)), smoothstep(-0.0009, 0.0009, u.y - h2));
    float misty = work < 0.0 ? wake : smoothstep(0.52, 0.74, work);
    float mist = strokes(s * vec2(0.8, 1.1) + vec2(-time * 2.2, 90.0), 21.0, 0.47) * smoothstep(0.60, 0.70, u.y) * smoothstep(0.90, 0.74, u.y) * misty * fog;
    vec3 veil = mix(night(haze), haze, misty);
    c = mix(c, mix(veil, vec3(dot(veil, vec3(0.33))), 0.12), mist * 0.75);

    float tall = clamp((0.86 - u.y) / 0.7, 0.0, 1.0), wind = sway * tall * (0.0011 * sin(time * 1.3 + s.x * 0.012) + 0.0007 * sin(time * 2.9 + s.x * 0.05 + s.y * 0.03));
    vec3 m = texture(mask, u + vec2(wind, wind * 0.3)).bgr;
    float back = texture(mask, u).b, above = u.y - hill(x);
    vec2 ground = sweep(local, 0.52, 0.16, 1.0);
    c = mix(c, painted(mix(mix(sky[0], sky[1], 0.35) * 0.55, haze, 0.08 + (0.30 + 0.16 * fog) * smoothstep(0.0, 0.16, above) + 0.22 * fog * strokes(s * vec2(0.9, 1.2) + vec2(-time * 2.0, 500.0), 12.0, 0.52) * smoothstep(0.0, 0.05, above)), ground), back);
    c = mix(c, mix(veil, vec3(1.0), 0.10), strokes(s * vec2(0.9, 1.0) + vec2(-time * 3.0, 10.0), 33.0, 0.55) * smoothstep(0.74, 0.82, u.y) * 0.45 * fog * misty);
    c = mix(c, painted(vec3(0.0), vec2(ground.x, 0.0)), m.b);
    float light = 0.50 + 0.80 * noise(s * 0.040) - 0.30 * smoothstep(0.2, 0.75, u.y) + 0.35 * exp(-reach / 220.0) + 0.35 * (hash(floor(s * 0.55)) - 0.5) * step(kind, 0.5);
    vec3 foliage = mix(leaf[1], leaf[0], clamp(light, 0.0, 1.0));
    float bloom = work < 0.0 ? wake : smoothstep(0.0, 0.10, (work - 0.62) / 0.30 * 1.1 - (noise(s * 0.030) * 0.6 + noise(s * 0.11) * 0.4));
    c = mix(c, mix(night(foliage) * (kind == 1.0 ? 1.0 : 0.42), foliage, bloom), m.g);
    if (fog > 0.5 && misty > 0.0)
        c = glowing(c, s, u.y, misty);
    float air = work < 0.0 ? 1.0 : smoothstep(0.70, 0.90, work);
    for (int i = 0; i < 3; i++) {
        vec4 f = flying(s, float(i));
        c = mix(c, mix(night(f.rgb), f.rgb, work < 0.0 ? wake : 1.0), f.a * air * (1.0 - 0.9 * m.b * step(float(i), 1.5)));
    }
    return c;
}

vec3 theirs(vec2 p)
{
    vec2 u = (p - artPlace.xy) / artPlace.zw;
    if (u.x > 0.998 || u.x < 0.0)
        return vec3(0.0);
    return pow(texture(art, vec2(max(u.x, 0.002), clamp(u.y, 0.001, 0.999))).rgb, vec3(2.2));
}

vec3 waiting(vec3 c)
{
    return mix(c, mix(vec3(dot(c, vec3(0.30, 0.50, 0.20))), c, 0.16) * vec3(0.50, 0.54, 0.64), grey);
}

vec3 torned(vec3 c, float d, float y, float power)
{
    if (d < -1.0)
        return c;
    float slab = noise(vec2(y * 0.021 + d * 0.02, d * 0.03 + kind));
    vec3 outside = rim * power * (0.20 * step(0.50, slab) * step(d, 5.0 + 9.0 * slab) + 0.95 * smoothstep(4.2, 0.7, d) * smoothstep(0.38, 0.50, noise(vec2(y * 0.045, 4.0))));
    return mix(c, outside, smoothstep(-1.0, 0.4, d));
}

vec3 settings(vec2 p)
{
    vec3 c = mix(vec3(0.0032, 0.0052, 0.0125), vec3(0.0075, 0.0120, 0.0270), strokes(p * vec2(1.0, 0.8) + vec2(time * 1.2, 0.0), 61.0, 0.50));
    c = mix(c, vec3(0.0120, 0.0180, 0.0390), strokes(p * vec2(0.8, 1.1) + vec2(-time * 0.8, 400.0), 72.0, 0.63) * 0.7);
    return torned(c, edge.x + 34.0 * torn(p.y, 17.0) - p.x, p.y, 1.0);
}

vec3 strip(vec2 p)
{
    vec3 c = vec3(0.0);
    float shown = 0.0, glint = 0.0;
    if (hasArt > 0.5) {
        float rough = noise(vec2(p.y * 0.045, 2.0)) * 0.55 + noise(vec2(p.y * 0.6, 7.0)) * 0.12 + noise(vec2((p.x - edge.x) * 0.02, p.y * 0.05)) * 0.18;
        float tip = reveal * 1.95 - (p.x - edge.x) / max(edge.y - edge.x, 1.0) - rough;
        shown = reveal >= 1.0 ? 1.0 : smoothstep(0.0, 0.02, tip);
        glint = reveal >= 1.0 || reveal <= 0.0 ? 0.0 : exp(-abs(tip - 0.01) * 90.0);
    }
    if (shown < 1.0)
        c = own(vec2(p.x - origin, p.y));
    if (shown > 0.0)
        c = mix(c, theirs(p), shown);
    c = waiting(c) + mix(sunColor, vec3(1.0), 0.4) * glint * 0.55;
    float left = edge.x + (edge.z > 0.0 ? 5.0 * rimPower.x + edge.z * torn(p.y, 20.0 + kind) : -9.0);
    float right = edge.y - (edge.w > 0.0 ? 5.0 * rimPower.y + edge.w * torn(p.y, kind) : -9.0);
    c = torned(c, p.x - right, p.y, rimPower.y);
    c = torned(c, left - p.x, p.y, rimPower.x);
    if (floorInk > 0.0) {
        float top = 720.0 - floorInk + 16.0 * facet(p.x / 21.0, 60.0 + kind) + 5.0 * facet(p.x / 7.0, 61.0);
        c *= smoothstep(0.5, -0.5, p.y - top);
    }
    return c + (hash(gl_FragCoord.xy + fract(time)) - 0.5) * 0.005 * step(0.002, dot(c, vec3(1.0))) * (1.0 - shown);
}

void main()
{
    vec2 p = vec2(gl_FragCoord.x - area.x, height - gl_FragCoord.y - area.y) * 1280.0 / area.z;
    color = vec4(pow(clamp(panel > 0.0 ? settings(p) : strip(p), 0.0, 1.0), vec3(1.0 / 2.2)), 1.0);
}
