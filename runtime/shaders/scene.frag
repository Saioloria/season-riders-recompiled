#version 450

#ifdef GROUND_ONLY
#define ON_GROUND true
#else
#define ON_GROUND false
#endif

layout(set = 2, binding = 0) uniform sampler2D pictures[9];

layout(set = 3, binding = 0) uniform Pixel {
    vec4 factor;
    vec4 fog_color;
    vec4 bump;
    ivec4 color_stage[2];
    ivec4 alpha_stage[2];
    ivec4 options;
    vec4 limits;
    vec4 mood;
    vec4 eye;
    vec4 haze;
    vec4 sun;
    vec4 tracks;
#ifdef EFFECTS
    vec4 kinds[2];
#endif
};

layout(location = 0) in vec4 color;
layout(location = 1) in vec4 places[4];
layout(location = 5) in vec2 fog_and_clip;
layout(location = 6) in vec3 world;

layout(location = 0) out vec4 result;

#ifdef EFFECTS
#include "parts/light.glsl"
#define color lit_color
#endif

const int DISABLE = 1, SELECT_FIRST = 2, SELECT_SECOND = 3, MODULATE = 4, MODULATE_TWICE = 5, MODULATE_FOUR = 6, ADD = 7, BUMP = 22;

vec4 look(int number, vec2 at)
{
    vec4 found = number == 0 ? texture(pictures[0], at) : number == 1 ? texture(pictures[1], at) : number == 2 ? texture(pictures[2], at) : texture(pictures[3], at);
    if ((options.z & 1 << number) != 0)
        found.a = 1.0;
    return found;
}

vec2 place(int number)
{
    return places[number].xy / places[number].z;
}

vec4 argument(int which, vec4 picture, vec4 current)
{
    int source = which & 15;
    vec4 value = source == 0 ? color : source == 1 ? current : source == 2 ? picture : source == 3 ? factor : vec4(0.0);
    if ((which & 16) != 0)
        value = 1.0 - value;
    return (which & 32) != 0 ? value.aaaa : value;
}

vec4 combine(int operation, vec4 first, vec4 second, vec4 current)
{
    switch (operation) {
    case SELECT_FIRST: return first;
    case SELECT_SECOND: return second;
    case MODULATE: return first * second;
    case MODULATE_TWICE: return clamp(first * second * 2.0, 0.0, 1.0);
    case MODULATE_FOUR: return clamp(first * second * 4.0, 0.0, 1.0);
    case ADD: return clamp(first + second, 0.0, 1.0);
    default: return current;
    }
}

#ifdef WATER
vec2 rocking = vec2(0.0);
vec3 mirrored = vec3(0.0);
#endif

vec4 stages()
{
    vec4 current = color;
    vec2 shift = vec2(0.0);
    for (int i = 0; i < 2; i++) {
        if (color_stage[i].x == DISABLE)
            break;
        vec4 picture = (options.y & 1 << i) != 0 ? look(i, place(i) + shift) : vec4(1.0);
        shift = vec2(0.0);
#ifdef WATER
        if (i == 1)
            mirrored = picture.rgb;
#endif
        if (color_stage[i].x == BUMP) {
            shift = vec2(bump.x * picture.r + bump.z * picture.g, bump.y * picture.r + bump.w * picture.g);
#ifdef WATER
            shift += rocking;
#endif
            continue;
        }
        vec4 mixed = combine(color_stage[i].x, argument(color_stage[i].y, picture, current), argument(color_stage[i].z, picture, current), current);
        float alpha = combine(alpha_stage[i].x, argument(alpha_stage[i].y, picture, current), argument(alpha_stage[i].z, picture, current), current).a;
        current = vec4(mixed.rgb, alpha);
    }
    return current;
}

const float DEEP = 0.14, LEVEL = 128.0 / 255.0;

float grain(vec2 at)
{
    vec2 cell = floor(at), part = fract(at);
    part = part * part * (3.0 - 2.0 * part);
    vec4 all = fract(sin(vec4(dot(cell, vec2(127.1, 311.7)), dot(cell + vec2(1.0, 0.0), vec2(127.1, 311.7)), dot(cell + vec2(0.0, 1.0), vec2(127.1, 311.7)), dot(cell + vec2(1.0), vec2(127.1, 311.7)))) * 43758.5453);
    return mix(mix(all.x, all.y, part.x), mix(all.z, all.w, part.x), part.y);
}

float pressed_height(vec2 at)
{
    return (textureLod(pictures[8], at / tracks.z, 0.0).r - LEVEL) / LEVEL * DEEP;
}

float snow_height(vec2 at)
{
    const float wide = 0.04;
    float pressed = pressed_height(at) * 2.0 + pressed_height(at + vec2(wide, wide)) + pressed_height(at + vec2(-wide, wide)) + pressed_height(at + vec2(wide, -wide)) + pressed_height(at - vec2(wide, wide));
    return pressed / 6.0 + (grain(at * 5.0) + 0.5 * grain(at * 13.0)) * 0.012;
}

vec4 snowy(vec4 surface)
{
    float bright = min(surface.r, min(surface.g, surface.b)), dull = max(surface.r, max(surface.g, surface.b)) - bright;
    float cover = smoothstep(tracks.w - 0.1, tracks.w + 0.08, bright) * (1.0 - smoothstep(0.16, 0.3, dull));
    vec2 aside = abs(world.xz - tracks.xy) / tracks.z;
    float distance_away = distance(eye.xyz, world), near = 1.0 - smoothstep(0.36, 0.46, max(aside.x, aside.y));
    if (mood.z < 0.5 || cover * near <= 0.0)
        return surface;
    vec3 look_at = normalize(eye.xyz - world);
    vec2 step_along = -look_at.xz / max(look_at.y, 0.25) * DEEP / 20.0, at = world.xz;
    float deep = 0.0;
    for (int i = 0; i < 20 && pressed_height(at) < -deep; i++) {
        at += step_along;
        deep += DEEP / 20.0;
    }
    const vec2 right = vec2(0.05, 0.0), down = vec2(0.0, 0.05);
    float here = snow_height(at);
    vec3 normal = normalize(vec3(here - snow_height(at + right), 0.05, here - snow_height(at + down)));
    float light = (0.45 + 0.55 * max(dot(normal, sun.xyz), 0.0)) / (0.45 + 0.55 * max(sun.y, 0.05)), pressed = clamp(-here / DEEP, 0.0, 1.0);
    vec3 lit = surface.rgb * clamp(light, 0.35, 1.5) * mix(vec3(1.0), vec3(0.62, 0.72, 0.88), pressed);
    float spark = fract(sin(dot(floor(world.xz * 60.0), vec2(12.9898, 78.233)) + dot(floor(look_at * 24.0), vec3(3.1, 7.7, 5.3))) * 43758.5453);
    lit += vec3(0.35) * step(0.9985, spark) * (1.0 - pressed) * (1.0 - smoothstep(6.0, 12.0, distance_away));
    return vec4(mix(surface.rgb, lit, cover * near), surface.a);
}

vec4 ground(int kind)
{
    vec4 mask = look(0, place(0)), first = look(1, place(1)), second = look(2, place(2)), third = look(3, place(3));
    if (kind == 1) {
        vec4 more = first;
        vec4 mixed = mix(second, third, mask.g);
        mixed = mix(mixed, texture(pictures[4], place(3)), mask.b);
        mixed = mix(mixed, texture(pictures[5], place(3)), more.r);
        mixed = mix(mixed, texture(pictures[6], place(3)), more.g);
        return snowy(mix(mixed, texture(pictures[7], place(3)), more.b));
    }
    vec4 mixed = mix(first, second, mask.g);
    if (kind == 2)
        return snowy(mix(mixed, third, mask.b)) * color * mask.a * 2.0;
    vec3 all = snowy(vec4(mix(mixed.rgb, third.rgb, mask.b), 1.0)).rgb;
    if (kind == 3)
        return vec4(all * color.rgb * mask.a * 2.0, clamp(clamp(mask.g + mask.b, 0.0, 1.0) + mask.r, 0.0, 1.0));
    vec4 lit = vec4(all, clamp(limits.y + mask.a, 0.0, 1.0)) * color;
    return lit * lit.a * 2.0;
}

#ifdef EFFECTS
#undef color
const float GROUND = 1.0, LEAVES = 3.0;
const vec3 GROUND_SHADE = vec3(0.60, 0.64, 0.72);

void light_up()
{
    lit_color = color;
    if (limits.z <= 0.0 || ambient.a < 0.5)
        return;
    vec3 facing = dot(normal, normal) > 0.0 ? normalize(normal) : vec3(0.0, 1.0, 0.0), base = ambient.rgb;
    if (light.y > 0.0)
        base *= mix(earth.rgb, sky.rgb, facing.y * 0.5 + 0.5);
    float whole = length(turned.xyz), sun = 1.0, open = 1.0;
    vec3 even = whole > 0.0 ? max(dot(turned.xyz * turned.w / whole, light_from), 0.0) * gain : vec3(0.0);
    vec3 direct = mix(max(color.rgb - ambient.rgb, 0.0), even, light.x), bright = clamp(base + direct, 0.0, 1.0);
    if (to_sun.w > 0.0)
        sun = sun_reaches(limits.z == LEAVES ? to_sun.xyz : facing);
    if (light.z > 0.0 && limits.z != LEAVES)
        open = mix(1.0, corners(), 0.85);
    vec3 dark = mix(base, min(base, bright * 0.65), smoothstep(0.0, 0.25, dot(facing, to_sun.xyz)));
    if (limits.z == GROUND)
        dark = bright * mix(vec3(1.0), GROUND_SHADE, smoothstep(0.3, 1.0, texture(pictures[0], place(0)).a * 2.0));
    lit_color.rgb = mix(dark, bright, sun) * open;
    if (lamp_look.x > 0.0) {
        vec3 warm = vec3(0.0);
        for (int i = 0; i < int(lamp_look.y); i++) {
            vec3 way = lamps[i].xyz - world;
            float away = max(length(way), 0.05), left = clamp(1.0 - away / 9.0, 0.0, 1.0);
            warm += vec3(1.0, 0.66, 0.32) * left * left * lamps[i].w * (limits.z == LEAVES ? 0.5 : 0.25 + 0.75 * max(dot(facing, way / away), 0.0));
        }
        lit_color.rgb += warm * lamp_look.x * (1.0 - clamp(dot(lit_color.rgb, vec3(0.3, 0.59, 0.11)) * 1.25, 0.0, 0.94));
    }
    lit_color.rgb = clamp(lit_color.rgb, 0.0, 1.0);
}

vec3 shown_kind()
{
    float kind = ON_GROUND ? 0.0 : kinds[0].x;
    return kind > 0.0 ? 0.5 + 0.5 * cos(kind * vec3(1.7, 2.9, 4.3)) : vec3(0.5);
}
#endif

#ifdef ABOVE
layout(location = 1) out vec4 surface;
#endif

#ifdef GROUND_ONLY
const float SAND = 5.0, PAVING = 6.0, EARTH = 7.0, ROCK = 8.0;

vec3 share_of(int stage, vec3 found)
{
    float kind = kinds[stage >> 2][stage & 3], green = smoothstep(0.0, 0.07, found.g - max(found.b * 1.12, found.r * 0.9));
    if (shown.y > 0.5) {
        float least = min(found.r, min(found.g, found.b));
        green = smoothstep(0.42, 0.62, least) * (1.0 - smoothstep(0.18, 0.32, max(found.r, max(found.g, found.b)) - least));
    }
    bool hard = kind == PAVING || kind == ROCK, soft = kind == SAND || kind == EARTH;
    return vec3(hard || soft ? 0.0 : green, soft ? 1.0 : 0.0, hard ? 1.0 : 0.0);
}

vec3 shares(int kind)
{
    vec4 mask = look(0, place(0)), more = look(1, place(1));
    vec3 second = share_of(2, look(2, place(2)).rgb), third = share_of(3, look(3, place(3)).rgb);
    if (kind == 1) {
        vec3 mixed = mix(mix(second, third, mask.g), share_of(4, texture(pictures[4], place(3)).rgb), mask.b);
        mixed = mix(mix(mixed, share_of(5, texture(pictures[5], place(3)).rgb), more.r), share_of(6, texture(pictures[6], place(3)).rgb), more.g);
        return mix(mixed, share_of(7, texture(pictures[7], place(3)).rgb), more.b);
    }
    return mix(mix(share_of(1, more.rgb), second, mask.g), third, mask.b);
}
#endif

#ifdef WATER
vec3 swell(vec2 at)
{
    vec2 cell = floor(at), part = fract(at), smooth_part = part * part * (3.0 - 2.0 * part), rise = 6.0 * part * (1.0 - part);
    float a = water_chance(cell), b = water_chance(cell + vec2(1.0, 0.0)), c = water_chance(cell + vec2(0.0, 1.0)), d = water_chance(cell + 1.0);
    return vec3(mix(mix(a, b, smooth_part.x), mix(c, d, smooth_part.x), smooth_part.y), rise.x * mix(b - a, d - c, smooth_part.y), rise.y * mix(c - a, d - b, smooth_part.x));
}

vec2 waves(vec2 at, float seconds, float close)
{
    vec2 all = swell(at * 0.45 + seconds * vec2(0.26, 0.17)).yz * 0.45 + swell(at.yx * 1.1 + seconds * vec2(-0.38, 0.29)).zy * 0.40;
    if (close > 0.0)
        all += (swell(at * 2.9 + seconds * vec2(0.62, -0.71)).yz * 0.32 + swell(at.yx * 6.3 + seconds * vec2(-0.9, 0.8)).zy * 0.20) * close;
    return all;
}

float below_water(vec2 at)
{
    vec2 on = (at - above.xy) * above.z;
    if (max(abs(on.x), abs(on.y)) > 0.49)
        return 9.0;
    float deep = textureLod(ground_depth, vec2(0.5 + on.x, 0.5 - on.y), 0.0).r;
    return deep >= 1.0 ? 9.0 : world.y - (shown.w - (deep - 0.5) * 240.0);
}

vec4 watery()
{
    vec3 way = looker() - world;
    float far = length(way), close = 1.0 - smoothstep(10.0, 34.0, far), strength = waves_now.y, seconds = waves_now.x;
    way /= far;
    vec2 wave = waves(world.xz, seconds, close) * (1.0 - smoothstep(60.0, 160.0, far));
    rocking = wave * 0.035 * strength;
    vec4 before = clamp(stages(), 0.0, 1.0);
    vec3 up = normalize(vec3(-wave.x * 0.22 * strength, 1.0, -wave.y * 0.22 * strength));
    float mirror = clamp((0.03 + 0.97 * pow(1.0 - max(dot(up, way), 0.0), 5.0)) * 1.2, 0.0, 1.0);
    vec4 all = vec4(mix(before.rgb, mirrored, mirror * 0.8 * strength), mix(before.a, 1.0, mirror * strength));
    float sun = to_sun.w > 0.0 ? sun_reaches(vec3(0.0, 1.0, 0.0)) : 1.0;
    vec2 slope = wave * 0.5;
    float spark = pow(max(dot(normalize(vec3(-slope.x, 1.0, -slope.y)), normalize(way + to_sun.xyz)), 0.0), 420.0);
    all.rgb = mix(all.rgb * 0.94, all.rgb, sun) + vec3(1.0, 0.96, 0.84) * min(spark * 1.1, 0.8) * sun * strength * (1.0 - smoothstep(22.0, 55.0, far));
    float below = below_water(world.xz + wave * 0.12);
    float foam = (1.0 - smoothstep(0.02, 0.16, below)) * smoothstep(0.38, 0.62, swell(world.xz * 3.1 + vec2(seconds * 0.25, seconds * 0.1)).x + 0.16 * sin(seconds * 0.9 + world.x * 0.4 + world.z * 0.3));
    all.rgb = mix(all.rgb, vec3(0.86, 0.91, 0.93), foam * 0.42 * strength);
    all.a *= mix(1.0, smoothstep(-0.01, 0.22, below), 0.92 * strength);
    return all;
}
#endif

#ifdef GROUND_ONLY
float print_at(vec2 at)
{
    return textureLod(track_map, at / track_place.z, 0.0).r * 1.9921875 - 1.0;
}

vec3 marked(vec3 surface)
{
    vec2 aside = abs(world.xz - track_place.xy) / max(track_place.z, 1.0);
    float near = (1.0 - smoothstep(0.34, 0.42, max(aside.x, aside.y))) * (1.0 - smoothstep(9.0, 14.0, distance(looker(), world)));
    if (track_place.w <= 0.0 || near <= 0.0)
        return surface;
    const float wide = 0.022;
    float here = print_at(world.xz), east = print_at(world.xz + vec2(wide, 0.0)), west = print_at(world.xz - vec2(wide, 0.0)), south = print_at(world.xz + vec2(0.0, wide)), north = print_at(world.xz - vec2(0.0, wide));
    if (abs(here) + abs(east) + abs(west) + abs(south) + abs(north) < 0.01)
        return surface;
    float bright = min(surface.r, min(surface.g, surface.b)), dull = max(surface.r, max(surface.g, surface.b)) - bright;
    float white = smoothstep(0.42, 0.6, bright) * (1.0 - smoothstep(0.16, 0.3, dull)), soft = max(shares(options.x).g, white);
    vec3 normal = normalize(vec3((west - east) * 0.6, 1.0, (north - south) * 0.6));
    float light = (0.35 + 0.65 * max(dot(normal, to_sun.xyz), 0.0)) / (0.35 + 0.65 * to_sun.y), pressed = clamp(-here, 0.0, 1.0);
    vec3 shaded = surface * clamp(light, 0.55, 1.35) * mix(vec3(1.0), mix(vec3(0.74, 0.71, 0.68), vec3(0.76, 0.84, 0.95), white), pressed);
    return mix(surface, shaded, soft * near);
}
#endif

void main()
{
    if (fog_and_clip.y < 0.0)
        discard;
#ifdef ABOVE
    lit_color = color;
    result = clamp(ground(options.x), 0.0, 1.0);
    surface = vec4(shares(options.x), result.a);
    return;
#elif defined(EFFECTS)
    light_up();
#endif
#ifdef EFFECTS
#ifdef WATER
    vec4 found = clamp(watery(), 0.0, 1.0);
#else
    vec4 found = clamp(ON_GROUND ? ground(options.x) : stages(), 0.0, 1.0);
#endif
#ifdef GROUND_ONLY
    if (shown.z > 0.0) {
        float least = min(found.r, min(found.g, found.b)), white = smoothstep(0.42, 0.62, least) * (1.0 - smoothstep(0.18, 0.32, max(found.r, max(found.g, found.b)) - least)), gray = dot(found.rgb, vec3(0.3, 0.59, 0.11));
        vec3 calm = mix(found.rgb / (1.0 + 0.16 * found.rgb * found.rgb), gray / (1.0 + 0.16 * gray * gray) * vec3(0.975, 1.0, 1.035), 0.6);
        found.rgb = mix(found.rgb, calm, white);
    }
    found.rgb = marked(found.rgb);
#endif
#else
    vec4 found = clamp(options.x == 0 ? stages() : ground(options.x), 0.0, 1.0);
#endif
    if (options.w != 0 && floor(found.a * 255.0 + 0.5) < limits.x)
        discard;
#if defined(EFFECTS) && !defined(GROUND_ONLY) && !defined(WATER)
    if (lamp_look.x > 0.0 && (kinds[0].x == 1.0 || kinds[0].x == 2.0)) {
        vec3 own = texture(pictures[0], place(0)).rgb;
        if (kinds[0].x == 1.0)
            found.rgb = mix(found.rgb, clamp(own * 1.2 + vec3(0.20, 0.13, 0.08), 0.0, 1.0), lamp_look.x * smoothstep(0.16, 0.34, own.r - own.b));
        else
            found.rgb = mix(found.rgb, max(found.rgb, own * vec3(1.08, 1.0, 0.86)), 0.7 * lamp_look.x);
    }
#endif
#ifdef EFFECTS
    if (shown.x > 1.5)
        found.rgb = mix(found.rgb, map_of_ground(world), 0.7);
    else if (shown.x > 0.0)
        found.rgb = shown_kind() * (0.4 + 0.6 * dot(found.rgb, vec3(0.3, 0.59, 0.11)));
#endif
#ifdef EFFECTS
    vec3 seen = mix(fog_color.rgb, found.rgb, fog_and_clip.x * (1.0 - mist_before(world, eye_place.xyz, mist)));
#else
    vec3 seen = mix(fog_color.rgb, found.rgb, fog_and_clip.x);
#endif
    if (mood.x > 0.0) {
        float away = distance(eye.xyz, world);
        seen = mix(vec3(dot(seen, vec3(0.3, 0.59, 0.11))), seen, 1.0 - 0.28 * mood.x) * mix(vec3(1.0), vec3(0.95, 0.99, 1.05), mood.x);
        seen = mix(seen, haze.rgb, mood.y * (1.0 - exp(-away / eye.w)));
        seen = mix(seen, seen * 0.93 + vec3(0.045, 0.055, 0.075), mood.w);
    }
    result = vec4(seen, found.a);
}
