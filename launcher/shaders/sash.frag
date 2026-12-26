in vec2 at;
out vec4 color;

uniform sampler2D sashIn, sashOut;
uniform vec3 skyColor;
uniform float lamp, outside, frost, time;

float pane(float p, vec2 range)
{
    return (p - range.x) / (range.y - range.x);
}

void main()
{
    vec2 u = (at - vec2(1350.0, 336.0)) / vec2(731.0, 519.0);
    vec4 inside = texture(sashIn, u);
    vec3 wood = decode(inside.rgb) * vec3(1.0, 0.62, 0.33) * lamp + decode(texture(sashOut, u).rgb) * skyColor * outside;
    vec2 p = vec2(-1.0);
    p.x = at.x < 1532.0 ? pane(at.x, vec2(1381, 1527)) : at.x < 1712.0 ? pane(at.x, vec2(1538, 1683))
        : at.x < 1892.0 ? pane(at.x, vec2(1742, 1886)) : pane(at.x, vec2(1899, 2045));
    p.y = at.y < 581.0 ? pane(at.y, vec2(372, 576)) : pane(at.y, vec2(587, 814));
    vec2 q = min(p, 1.0 - p);
    float corner = q.x * 1.1 + q.y * 0.8 + min(q.x, q.y) * 1.5, ice = clouds(at * 0.030) * 0.55 + grain(at * 0.22) * 0.18 + grain(at * 0.6) * 0.10;
    float low = smoothstep(0.35, 1.0, p.y) * 0.16, cover = frost * smoothstep(0.10, -0.16, corner - ice - low + 0.12);
    cover *= step(0.0, q.x) * step(0.0, q.y);
    float shine = smoothstep(0.06, 0.0, abs(fract((p.x * 0.35 + p.y) * 0.5 + 0.18) - 0.5)) * 0.012 * outside;
    vec3 glass = (skyColor * 0.55 + 0.25) * cover * outside * (0.75 + 0.5 * grain(at * 0.35)) + vec3(1.0, 0.7, 0.4) * shine * lamp;
    color = vec4(wood * inside.a + glass * (1.0 - inside.a), inside.a + cover * 0.80 * (1.0 - inside.a));
}
