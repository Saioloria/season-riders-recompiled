in vec2 uv;
out vec4 color;

uniform sampler2D picture, soft, softer;
uniform float away, dark, bright;

vec3 tone(vec3 x)
{
    return clamp(x * (2.51 * x + 0.03) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

void main()
{
    vec3 c = drawn(picture, uv).rgb * bright, blurred = drawn(soft, uv).rgb * bright;
    c += max(blurred - 0.45, vec3(0.0)) * 0.16;
    c = mix(c, drawn(softer, uv).rgb * 0.42, away);
    vec2 p = uv - 0.5;
    c *= 1.0 - 0.42 * smoothstep(0.18, 0.62, dot(p, p) * 1.6);
    c = pow(tone(c * 1.02), vec3(1.0 / 2.2)) * dark;
    color = vec4(c + (hash(gl_FragCoord.xy) - 0.5) / 255.0, 1.0);
}
