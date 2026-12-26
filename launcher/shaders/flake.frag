in vec2 at;
in float strength, turned;
flat in float number;
out vec4 color;

uniform float kind;
uniform vec3 light;

void main()
{
    float shape, choice = hash(vec2(number, 3.0));
    vec3 c;
    if (kind == 0.0) {
        float width = 0.62 * sqrt(max(0.0, 1.0 - at.x * at.x)) * (1.0 - 0.35 * at.x);
        shape = smoothstep(width, width - 0.12, abs(at.y));
        c = mix(vec3(0.62, 0.10, 0.01), vec3(0.85, 0.34, 0.03), choice) * (0.55 + 0.75 * max(turned, 0.0));
        c *= 1.0 - 0.35 * smoothstep(0.05, 0.0, abs(at.y));
    } else if (kind == 1.0) {
        shape = pow(max(0.0, 1.0 - length(at)), 1.4);
        c = vec3(0.95, 0.97, 1.05);
    } else if (kind == 2.0) {
        vec2 p = at + vec2(0.15, 0.0);
        shape = smoothstep(0.95, 0.78, length(p * vec2(1.0, 1.25)) + 0.35 * smoothstep(0.25, 0.0, abs(at.y)) * step(0.45, at.x));
        c = mix(vec3(0.95, 0.45, 0.58), vec3(1.0, 0.75, 0.82), choice) * (0.7 + 0.5 * max(turned, 0.0));
    } else {
        shape = pow(max(0.0, 1.0 - length(at)), 2.0) * 0.55;
        c = vec3(1.3, 0.70, 0.38);
    }
    color = vec4(c * light, shape * strength);
}
