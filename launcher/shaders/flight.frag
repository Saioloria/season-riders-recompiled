in vec2 uv;
out vec4 color;

uniform sampler2D view, live, mask, room0, room1, day0, day1;
uniform vec4 before, now, after, rest, pose0, pose1;
uniform vec3 skyColor, sunColor;
uniform float part, lamp, fresh, ready[4];

const float FOCUS = 30.2 / 36.0, SHAPE = 16.0 / 9.0;
const int BLUR = 8;
const vec3 LAMP = vec3(1.0, 0.62, 0.33);

vec2 seen_from(vec4 pose, vec4 eye)
{
    if (eye.y < 0.12 || pose.y < 0.12)
        return uv;
    vec2 place = vec2(eye.x + (uv.x - 0.5) * eye.y / FOCUS, eye.z - ((uv.y - 0.5) / SHAPE - eye.w) * eye.y / FOCUS);
    return vec2(0.5 + FOCUS * (place.x - pose.x) / pose.y, 0.5 + SHAPE * (pose.w + FOCUS * (pose.z - place.y) / pose.y));
}

float covers(vec2 at)
{
    vec2 margin = min(at, 1.0 - at);
    return smoothstep(0.0, 0.004, min(margin.x, margin.y));
}

vec4 frame(sampler2D room, sampler2D day, vec2 seen)
{
    vec2 at = clamp(seen, vec2(0.0), vec2(1.0));
    vec3 inside = decode(texture(room, at).rgb), light = texture(day, at).rgb;
    vec3 surface = inside / LAMP;
    surface /= max(max(surface.r, max(surface.g, surface.b)), 0.0001);
    vec2 outside = decode(vec3(light.rg, 0.0)).rg;
    return vec4(inside * lamp + surface * (skyColor * outside.r + sunColor * outside.g), light.b);
}

vec4 medals(vec4 c, vec2 at)
{
    vec2 pixel = at * ROOM;
    if (pixel.x < 85.0 || pixel.x > 1215.0 || pixel.y < 340.0 || pixel.y > 730.0)
        return c;
    int number = clamp(int((pixel.x - 80.65) / 282.7), 0, 3), thing = int(texelFetch(mask, ivec2(pixel), 0).r * 255.0 / 16.0 + 0.5);
    if (thing < 1 || thing > 4)
        return c;
    float inside = smoothstep(0.47, 0.53, texture(mask, at).g);
    if (number == 1)
        c.rgb *= mix(vec3(1.0), vec3(0.80, 1.0, 1.32), inside);
    return vec4(finished(c.rgb, pixel, number, ready[number], inside), c.a);
}

void main()
{
    vec4 c = vec4(0.0);
    for (int i = 0; i < BLUR; i++) {
        float moment = (float(i) + 0.5) / float(BLUR);
        vec4 eye = moment < 0.5 ? mix(before, now, moment * 2.0) : mix(now, after, moment * 2.0 - 1.0);
        vec2 at0 = seen_from(pose0, eye), at1 = seen_from(pose1, eye);
        float share0 = (1.0 - part) * covers(at0) + 0.0001, share1 = part * covers(at1) + 0.0001;
        vec4 seen = (frame(room0, day0, at0) * share0 + frame(room1, day1, at1) * share1) / (share0 + share1);
        c += medals(seen, seen_from(rest, eye)) / float(BLUR);
    }
    vec3 all = c.rgb + drawn(view, uv).rgb * (1.0 - c.a);
    color = vec4(mix(drawn(live, uv).rgb, all, fresh), 1.0);
}
