uniform float time, kind, push, amount;
uniform vec4 area;
out vec2 at;
out float strength, turned;
flat out float number;

float pick(float n)
{
    return fract(sin(n * 127.1) * 43758.5453);
}

void main()
{
    float i = float(gl_InstanceID);
    at = vec2(gl_VertexID % 2, gl_VertexID / 2) * 2.0 - 1.0;
    number = i;
    float z = mix(0.75, 2.2, pow(pick(i + 0.3), 0.7));
    float speed = (kind == 1.0 ? 0.055 : kind == 3.0 ? 0.012 : 0.075) * (0.6 + pick(i + 5.0));
    float t = time * speed / z + pick(i) * 7.0, y = fract(t + pick(i + 2.0));
    float sway = 0.05 * sin(time * (0.5 + pick(i + 7.0)) + i) * (kind == 1.0 ? 0.5 : 1.0);
    float x = fract(pick(i + 1.0) + time * 0.02 / z + sway + (kind == 3.0 ? 0.0 : 0.10 * sin(t * 6.0 + i)));
    vec2 p = vec2(x, y) * 1.24 - 0.12;
    p = area.xy + ((p - 0.5) * (1.0 + push * 2.0 / z) + 0.5) * area.zw;
    float size = (kind == 0.0 ? 0.0085 : kind == 1.0 ? 0.0036 : kind == 2.0 ? 0.0060 : 0.0026) / z * (0.6 + 0.8 * pick(i + 9.0));
    float angle = time * (1.0 + pick(i + 3.0) * 2.0) * (kind == 1.0 ? 0.3 : 1.0) + i;
    bool round_one = kind == 1.0 || kind == 3.0;
    turned = round_one ? 1.0 : cos(time * (1.4 + pick(i + 4.0) * 2.2) + i);
    vec2 o = at * vec2(1.0, round_one ? 1.0 : max(0.12, abs(turned)));
    o = mat2(cos(angle), sin(angle), -sin(angle), cos(angle)) * o * size;
    p += vec2(o.x, o.y * 16.0 / 9.0);
    strength = smoothstep(0.0, 0.08, y) * smoothstep(1.0, 0.9, y) * clamp(2.4 - z, 0.25, 1.0) * amount;
    gl_Position = vec4(p.x * 2.0 - 1.0, 1.0 - p.y * 2.0, 0.0, 1.0);
}
