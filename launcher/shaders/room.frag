in vec2 uv;
out vec4 color;

uniform sampler2D roomSky, roomSun, roomLamp, roomFill, roomNormal, roomColor, mask, view;
uniform sampler2D medalSky, medalSun, medalLamp, medalFill;
uniform vec3 skyColor, sunColor, glow;
uniform float hot[15], ready[4], lamp, outside, chosen, time;

const vec3 LAMP = vec3(1.0, 0.62, 0.33);
const vec4 MEDALS = vec4(60.0, 180.0, 1190.0, 560.0);

vec3 lit(vec3 sky, vec3 sun, vec3 lantern, vec3 fill)
{
    return sky * skyColor * 0.9 * outside + sun * sunColor * 0.55 * outside + lantern * LAMP * lamp +
           fill * (vec3(0.50, 0.60, 0.90) * 0.22 + skyColor * 0.04 * outside);
}

vec3 medal(vec2 pixel, int number, float inside)
{
    vec2 at = (pixel - MEDALS.xy) / MEDALS.zw;
    vec2 local = (pixel - vec2(222.0 + 282.7 * float(number), 566.0)) / 125.0;
    vec3 done = lit(decode(texture(medalSky, at).rgb), decode(texture(medalSun, at).rgb), decode(texture(medalLamp, at).rgb),
                    decode(texture(medalFill, at).rgb));
    if (number == 1)
        done *= mix(vec3(1.0), vec3(0.80, 1.0, 1.32), smoothstep(1.35, 1.0, length(local * vec2(1.0, 0.86) - vec2(0.0, 0.04))));
    if (float(number) == chosen && ready[number] > 0.999) {
        float sheen = pow(max(0.0, 1.0 - abs(fract(time * 0.085) * 9.0 - 1.5 - (local.x - local.y)) * 1.6), 2.0);
        done *= 1.0 + 0.55 * sheen * smoothstep(1.02, 0.94, length(local));
    }
    return finished(done, pixel, number, ready[number], inside);
}

void main()
{
    vec2 u = uv, pixel = u * ROOM;
    vec3 marks = texture(mask, u).rgb;
    int thing = int(texelFetch(mask, ivec2(pixel), 0).r * 255.0 / 16.0 + 0.5);
    vec3 c = lit(decode(texture(roomSky, u).rgb), decode(texture(roomSun, u).rgb), decode(texture(roomLamp, u).rgb),
                 decode(texture(roomFill, u).rgb));
    if (pixel.x > 85.0 && pixel.x < 1215.0 && pixel.y > 340.0 && pixel.y < 730.0)
        c = medal(pixel, clamp(int((pixel.x - 80.65) / 282.7), 0, 3),
                  thing > 0 && thing < 5 ? smoothstep(0.47, 0.53, marks.g) : 0.0);
    vec3 surface = pow(texture(roomColor, u).rgb, vec3(2.2)), n = texture(roomNormal, u).rgb * 2.0 - 1.0;
    vec2 away = (glow.xy - u) * vec2(16.0 / 9.0, 1.0);
    vec3 to = normalize(vec3(away.x, -0.10, -away.y));
    c += surface * max(dot(n, to), 0.0) * LAMP * glow.z / (1.0 + dot(away, away) * 150.0);
    if (thing > 0 && thing < 15) {
        float warm = hot[thing], inside = smoothstep(0.47, 0.53, marks.g);
        c *= 1.0 + 0.42 * warm * inside;
        c += vec3(1.0, 0.74, 0.40) * warm * (exp(-pow((marks.g - 0.5) / 0.022, 2.0)) * 0.55 + (1.0 - inside) * pow(marks.g * 2.0, 3.0) * 0.20);
    }
    if (marks.b < 0.999)
        c = mix(drawn(view, uv).rgb, c, marks.b);
    color = vec4(c, 1.0);
}
