in vec2 uv;
out vec4 color;

uniform sampler2D view, live, mask, room0, room1, day0, day1;
uniform vec4 now, rest, pose0, pose1;
uniform vec3 skyColor, sunColor;
uniform float part, lamp, fresh, ready[4];

const float FOCUS = 30.2 / 36.0, SHAPE = 16.0 / 9.0;
const vec3 LAMP = vec3(1.0, 0.62, 0.33);

vec2 seen_from(vec4 pose)
{
    if (now.y < 0.12 || pose.y < 0.12)
        return uv;
    vec2 place = vec2(now.x + (uv.x - 0.5) * now.y / FOCUS, now.z - ((uv.y - 0.5) / SHAPE - now.w) * now.y / FOCUS);
    return vec2(0.5 + FOCUS * (place.x - pose.x) / pose.y, 0.5 + SHAPE * (pose.w + FOCUS * (pose.z - place.y) / pose.y));
}

vec4 frame(sampler2D room, sampler2D day, vec4 pose)
{
    vec2 at = clamp(seen_from(pose), vec2(0.0), vec2(1.0));
    vec3 inside = decode(texture(room, at).rgb), light = texture(day, at).rgb;
    vec3 surface = inside / LAMP;
    surface /= max(max(surface.r, max(surface.g, surface.b)), 0.0001);
    vec2 outside = decode(vec3(light.rg, 0.0)).rg;
    return vec4(inside * lamp + surface * (skyColor * outside.r + sunColor * outside.g), light.b);
}

void main()
{
    vec4 c = mix(frame(room0, day0, pose0), frame(room1, day1, pose1), part);
    vec2 at = seen_from(rest), pixel = at * ROOM;
    if (pixel.x > 85.0 && pixel.x < 1215.0 && pixel.y > 340.0 && pixel.y < 730.0) {
        int number = clamp(int((pixel.x - 80.65) / 282.7), 0, 3), thing = int(texelFetch(mask, ivec2(pixel), 0).r * 255.0 / 16.0 + 0.5);
        if (thing > 0 && thing < 5) {
            float inside = smoothstep(0.47, 0.53, texture(mask, at).g);
            if (number == 1)
                c.rgb *= mix(vec3(1.0), vec3(0.80, 1.0, 1.32), inside);
            c.rgb = finished(c.rgb, pixel, number, ready[number], inside);
        }
    }
    vec3 all = c.rgb + drawn(view, uv).rgb * (1.0 - c.a);
    color = vec4(mix(drawn(live, uv).rgb, all, fresh), 1.0);
}
