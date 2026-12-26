vec3 finished(vec3 done, vec2 pixel, int number, float amount, float inside)
{
    vec2 local = (pixel - vec2(222.0 + 282.7 * float(number), 566.0)) / 125.0;
    vec3 grey = vec3(dot(done, vec3(0.32, 0.54, 0.14))) * vec3(0.44, 0.45, 0.47);
    float rise = amount * 1.5 - 0.25;
    float level = (1.0 - local.y) * 0.5 + (clouds(local * 5.0 + float(number) * 3.0) - 0.5) * 0.30;
    float built = amount > 0.999 ? 1.0 : smoothstep(rise + 0.012, rise - 0.012, level);
    float edge = smoothstep(0.07, 0.0, abs(level - rise)) * step(0.004, amount) * step(amount, 0.998);
    vec3 c = mix(grey, done, built) + vec3(1.0, 0.72, 0.36) * edge * (0.12 + dot(done, vec3(0.3))) * 2.0;
    return mix(done, c, inside);
}
