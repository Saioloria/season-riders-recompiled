#version 450

#if defined(MAP) || defined(EARTH)
#define ON_GROUND true
#elif defined(LOOKS)
#define ON_GROUND false
#else
#define ON_GROUND (options.x > 0)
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
#ifdef LOOKS
    vec4 kinds[2];
    vec4 crown;
#endif
};

layout(location = 0) in vec4 color;
layout(location = 1) in vec4 places[4];
layout(location = 5) in vec2 fog_and_clip;
layout(location = 6) in vec3 world;

layout(location = 0) out vec4 result;

#ifdef LOOKS
layout(set = 2, binding = 9) uniform sampler2DShadow sun_map;
layout(set = 2, binding = 10) uniform sampler2D shade_map;
layout(set = 2, binding = 11) uniform sampler2D depth_map;
layout(set = 2, binding = 12) uniform sampler2DShadow roof_map;
layout(set = 2, binding = 13) uniform sampler2DArray patterns;

layout(set = 3, binding = 1) uniform Looks {
    mat4 sun_space[3];
    vec4 texels;
    vec4 to_sun;
    vec4 strength;
    vec4 screen;
    vec4 lens;
    vec4 sky;
    vec4 earth;
    vec4 season;
    vec4 track_place;
    vec4 looker;
    mat4 roof_space;
    vec4 lamps[8];
    vec4 lamp_look;
    vec4 detail;
};

layout(location = 7) in vec3 normal;
layout(location = 8) in vec4 shade;
layout(location = 9) in vec4 turned;
layout(location = 10) in vec3 gain;
layout(location = 11) flat in vec3 light_from;

const float WINTER = 2.0;

vec4 lit_color;
vec3 base_light;
float covered = 0.0, sunlit = 1.0;
vec3 sparkle = vec3(0.0);
#ifdef MAP
layout(location = 1) out vec4 kind_result;
float grass = 0.0;
#endif

const float FIGURE = 4.0, LEAVES = 3.0, GROUND = 1.0, PARTS = 3.0;
const vec3 GROUND_SHADE = vec3(0.56, 0.6, 0.68), SNOW_SHADE = vec3(0.9, 0.98, 1.12);

float sun_reaches(vec3 facing)
{
    for (int i = 0; i < 3; i++) {
        float slope = 1.0 - clamp(dot(facing, to_sun.xyz), 0.0, 1.0);
        vec3 from = world + facing * texels[i] * (1.0 + 2.5 * slope) + to_sun.xyz * texels[i] * 1.5;
        vec3 at = (sun_space[i] * vec4(from, 1.0)).xyz;
        float edge = max(abs(at.x), abs(at.y));
        if (edge > 0.97)
            continue;
        vec2 middle = vec2((at.x * 0.5 + 0.5 + float(i)) / PARTS, 0.5 - at.y * 0.5), wide = vec2(1.0 / PARTS, 1.0) * texels.w * 1.25;
        float light = 0.0, all = 0.0;
        for (int y = -2; y <= 2; y++)
            for (int x = -2; x <= 2; x++) {
                float weight = (3.0 - abs(float(x))) * (3.0 - abs(float(y)));
                light += weight * textureLod(sun_map, vec3(middle + vec2(x, y) * wide, clamp(at.z, 0.0, 1.0)), 0.0);
                all += weight;
            }
        return i == 2 ? mix(light / all, 1.0, smoothstep(0.7, 0.97, edge)) : light / all;
    }
    return 1.0;
}

vec2 traced()
{
    vec2 size = vec2(textureSize(shade_map, 0)), at = gl_FragCoord.xy * screen.xy * size - 0.5, part = fract(at), sum = vec2(0.0);
    ivec2 cell = ivec2(floor(at));
    float here = lens.x / (gl_FragCoord.z - lens.y), all = 0.0;
    for (int i = 0; i < 4; i++) {
        ivec2 step_to = ivec2(i & 1, i >> 1), place_at = clamp(cell + step_to, ivec2(0), ivec2(size) - 1);
        float there = lens.x / (texelFetch(depth_map, place_at, 0).r - lens.y);
        float weight = (step_to.x == 1 ? part.x : 1.0 - part.x) * (step_to.y == 1 ? part.y : 1.0 - part.y);
        weight = (weight + 0.001) / (0.001 + abs(there - here) / here);
        sum += weight * texelFetch(shade_map, place_at, 0).rg;
        all += weight;
    }
    return sum / all;
}

void light_up()
{
    base_light = shade.rgb;
    lit_color = color;
    if (limits.z <= 0.0 || shade.a < 0.5)
        return;
    if (strength.y > 0.0 && dot(normal, normal) > 0.0)
        base_light *= mix(vec3(1.0), mix(earth.rgb, sky.rgb, normalize(normal).y * 0.5 + 0.5), strength.y);
    float reach = dot(turned.xyz, turned.xyz) > 0.0 ? turned.w / length(turned.xyz) : 0.0;
    vec3 even = clamp(base_light + max(dot(turned.xyz * reach, light_from), 0.0) * gain, 0.0, 1.0);
    lit_color.rgb = mix(clamp(color.rgb + base_light - shade.rgb, 0.0, 1.0), even, strength.z);
    base_light = clamp(base_light, 0.0, 1.0);
}

vec3 brightness(float kind, float baked)
{
    vec3 facing = dot(normal, normal) > 0.0 ? normalize(normal) : to_sun.xyz;
    if (kind == LEAVES)
        facing = to_sun.xyz;
#ifdef MAP
    vec2 rays = vec2(1.0);
#else
    vec2 rays = strength.y > 0.0 && kind != LEAVES ? traced() : vec2(1.0);
#endif
    float light = strength.x > 0.0 ? sun_reaches(facing) : 1.0;
    light = 1.0 - (1.0 - light) * strength.x;
    light = min(light, 1.0 - (1.0 - rays.y) * strength.y);
    sunlit = light;
    vec3 dark = clamp(base_light / max(lit_color.rgb, vec3(0.01)), 0.0, 1.0);
    if (kind == GROUND)
        dark = min(dark, GROUND_SHADE);
    dark = mix(dark, max(dot(dark, vec3(0.3, 0.59, 0.11)), 0.7) * SNOW_SHADE, covered);
    dark = mix(vec3(1.0), dark, baked);
    vec3 bright = vec3(1.0 + 0.16 * strength.x + 0.1 * strength.y);
    return mix(dark * (1.0 + 0.06 * strength.x + 0.1 * strength.y), bright, light) * (1.0 - (1.0 - rays.x) * strength.y);
}
#endif

#ifdef LOOKS
#define color lit_color
#endif

#ifdef LOOKS
const float LAMP = 1.0, WINDOW = 2.0, GRASS = 4.0, LAMP_REACH = 14.0;
const vec3 WARM = vec3(1.0, 0.62, 0.28);

float kind_at(int stage)
{
    return kinds[stage >> 2][stage & 3];
}

vec3 lamp_light(float kind)
{
    vec3 facing = dot(normal, normal) > 0.0 ? normalize(normal) : vec3(0.0, 1.0, 0.0), all = vec3(0.0);
    for (int i = 0; i < int(lamp_look.y); i++) {
        vec3 way = lamps[i].xyz - world;
        float away = max(length(way), 0.01), left = clamp(1.0 - away / LAMP_REACH, 0.0, 1.0);
        all += left * left * 1.4 * lamps[i].w * (kind == LEAVES ? 0.6 : 0.3 + 0.7 * max(dot(facing, way / away), 0.0));
    }
    return all * WARM * lamp_look.x;
}

vec3 lamps_on(vec3 found, vec3 before)
{
    vec2 at = fract(places[0].xy / places[0].z);
    vec3 own = texture(pictures[0], places[0].xy / places[0].z).rgb;
    if (kind_at(0) == WINDOW)
        return mix(found, max(found, own), 0.8 * lamp_look.x);
    if (kind_at(0) == LAMP && at.x < 0.36 && at.y < 0.32)
        return mix(found, clamp(own * 1.5, 0.0, 1.0), lamp_look.x);
    return found + before / max(lit_color.rgb, vec3(0.3)) * lamp_light(limits.z);
}
#endif

float grain(vec2 at)
{
    vec2 cell = floor(at), part = fract(at);
    part = part * part * (3.0 - 2.0 * part);
    vec4 all = fract(sin(vec4(dot(cell, vec2(127.1, 311.7)), dot(cell + vec2(1.0, 0.0), vec2(127.1, 311.7)), dot(cell + vec2(0.0, 1.0), vec2(127.1, 311.7)), dot(cell + vec2(1.0), vec2(127.1, 311.7)))) * 43758.5453);
    return mix(mix(all.x, all.y, part.x), mix(all.z, all.w, part.x), part.y);
}

#ifdef LOOKS
const float SAND = 5.0, WOOD = 10.0, PLANK = 11.0;
const float PATTERN[7] = float[7](0.0, 3.0, 1.0, 2.0, 4.0, 5.0, 5.0), ROUGH[7] = float[7](0.8, 0.4, 0.85, 1.2, 1.3, 0.9, 0.9);
const vec3 WEIGHTS = vec3(0.3, 0.59, 0.11);

const float WATER_PATTERN = 6.0;

vec3 leafy(vec3 surface)
{
    vec3 from = (world - crown.xyz) / crown.w, way = normalize(world - looker.xyz);
    float deep = clamp(length(from) * 1.5, 0.0, 1.0), side = dot(normalize(from + vec3(0.0, 0.12, 0.0)), to_sun.xyz);
    float round_light = mix(0.78, 1.24, smoothstep(-0.7, 0.9, side)) * mix(0.78, 1.05, deep * deep);
    float through = pow(max(dot(way, to_sun.xyz), 0.0), 4.0) * sunlit * smoothstep(0.3, 0.9, deep);
    return surface * mix(1.0, round_light, detail.y) + surface * vec3(1.25, 1.1, 0.45) * through * detail.y;
}

vec2 waves(vec2 at, vec2 across, vec2 along, float close)
{
    float seconds = season.z;
    vec2 all = textureGrad(patterns, vec3(at * 0.07 + seconds * vec2(0.010, 0.007), WATER_PATTERN), across * 0.07, along * 0.07).rg - 0.5;
    all += (textureGrad(patterns, vec3(at.yx * 0.19 + seconds * vec2(-0.021, 0.016), WATER_PATTERN), across.yx * 0.19, along.yx * 0.19).gr - 0.5) * 0.8;
    if (close > 0.0)
        all += (textureGrad(patterns, vec3(at * 0.67 + seconds * vec2(0.045, -0.06), WATER_PATTERN), across * 0.67, along * 0.67).rg - 0.5) * 0.6 * close;
    return all;
}

float below_water(vec2 at)
{
    float deep = lens.x / (textureLod(depth_map, at, 0.0).r - lens.y), here = lens.x / (gl_FragCoord.z - lens.y);
    return (deep / here - 1.0) * max(looker.y - world.y, 0.0);
}

float relief(vec3 tilt, vec3 up)
{
    vec3 bent = normalize(up - tilt);
    return (0.5 + 0.5 * max(dot(bent, to_sun.xyz), 0.0)) / (0.5 + 0.5 * max(dot(up, to_sun.xyz), 0.0));
}

vec3 pattern_of(vec2 at, vec2 across, vec2 along, float number, float near, float close)
{
    float part = grain(at * 0.21);
    vec3 wide = mix(textureGrad(patterns, vec3(at * 0.8, number), across * 0.8, along * 0.8).rgb, textureGrad(patterns, vec3(at * 0.8 + vec2(0.37, 0.61), number), across * 0.8, along * 0.8).rgb, smoothstep(0.35, 0.65, part)) - 0.5;
    vec3 fine = close > 0.0 ? textureGrad(patterns, vec3(at * 2.3, number), across * 2.3, along * 2.3).rgb - 0.5 : vec3(0.0);
    return wide * near * 0.8 + fine * close;
}

vec3 detailed(vec3 surface, float kind, vec2 on_picture)
{
    if (detail.x <= 0.0 || kind < SAND || kind > PLANK)
        return surface;
    float far = distance(looker.xyz, world), near = 1.0 - smoothstep(22.0, 55.0, far), close = 1.0 - smoothstep(8.0, 20.0, far);
    if (near <= 0.0)
        return surface;
    int row = int(kind - SAND + 0.5);
    float number = PATTERN[row], amount = ROUGH[row] * detail.x * (1.0 - smoothstep(0.01, 0.08, surface.g - max(surface.r, surface.b)));
    vec3 up = dot(normal, normal) > 0.0 ? normalize(normal) : vec3(0.0, 1.0, 0.0), found = vec3(0.0), tilt = vec3(0.0), across = dFdx(world), along = dFdy(world);
    if (number >= 4.0) {
        vec2 at = kind == PLANK ? on_picture.yx : on_picture, right = dFdx(at), down = dFdy(at);
        found = pattern_of(at * 1.7, right * 1.7, down * 1.7, number, near, close);
        vec3 side = across * down.y - along * right.y, length_way = along * right.x - across * down.x;
        float turn = right.x * down.y - right.y * down.x;
        side = dot(side, side) > 0.0 ? normalize(side) * sign(turn) : vec3(0.0);
        length_way = dot(length_way, length_way) > 0.0 ? normalize(length_way) * sign(turn) : vec3(0.0);
        tilt = side * found.x + length_way * found.y;
    } else {
        vec3 share = pow(abs(up), vec3(5.0));
        share /= share.x + share.y + share.z;
        if (share.y > 0.03) {
            vec3 part = pattern_of(world.xz, across.xz, along.xz, number, near, close) * share.y;
            found += part;
            tilt += vec3(part.x, 0.0, part.y);
        }
        if (share.x > 0.03) {
            vec3 part = pattern_of(world.zy, across.zy, along.zy, number, near, close) * share.x;
            found += part;
            tilt += vec3(0.0, part.y, part.x);
        }
        if (share.z > 0.03) {
            vec3 part = pattern_of(world.xy, across.xy, along.xy, number, near, close) * share.z;
            found += part;
            tilt += vec3(part.x, part.y, 0.0);
        }
    }
    return surface * clamp((1.0 + found.z * 0.9 * amount) * mix(1.0, relief(tilt * 1.9 * amount, up), 0.35 + 0.65 * sunlit), 0.4, 1.7);
}
#endif

#ifdef EARTH
const float EARTH_KIND = 7.0;
float sandy = 0.0, bare = 0.0;
#endif

vec4 layer(int stage, vec4 texel, float share)
{
#ifdef EARTH
    sandy = kind_at(stage) == SAND ? max(sandy, share) : sandy;
    bare = kind_at(stage) == EARTH_KIND ? max(bare, share) : bare;
#endif
#ifdef MAP
    return vec4(texel.rgb, kind_at(stage) == GRASS ? smoothstep(0.0, 0.06, texel.g - max(texel.b * 1.1, texel.r * 0.88)) : 0.0);
#endif
#ifdef LOOKS
    if (lamp_look.z > 0.0 && kind_at(stage) > 0.0)
        return vec4(0.5 + 0.5 * cos(6.2832 * (kind_at(stage) * 0.382 + vec3(0.0, 0.33, 0.67))), texel.a);
#endif
#if defined(LOOKS) && !defined(MAP)
    if (share > 0.02)
        return vec4(detailed(texel.rgb, kind_at(stage), vec2(0.0)), texel.a);
#endif
    return texel;
}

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
        if (color_stage[i].x == BUMP) {
            shift = vec2(bump.x * picture.r + bump.z * picture.g, bump.y * picture.r + bump.w * picture.g);
#ifdef WATER
            shift = shift * mix(1.0, 0.35, detail.z) + rocking;
#endif
            continue;
        }
        vec4 mixed = combine(color_stage[i].x, argument(color_stage[i].y, picture, current), argument(color_stage[i].z, picture, current), current);
        float alpha = combine(alpha_stage[i].x, argument(alpha_stage[i].y, picture, current), argument(alpha_stage[i].z, picture, current), current).a;
        current = vec4(mixed.rgb, alpha);
#ifdef WATER
        mirrored = picture.rgb;
#endif
    }
    return current;
}

#ifdef WATER
vec4 watery()
{
    vec3 way = looker.xyz - world;
    float far = length(way), close = 1.0 - smoothstep(12.0, 45.0, far), seconds = season.z;
    way /= far;
    vec2 across = dFdx(world.xz), along = dFdy(world.xz), wave = waves(world.xz, across, along, close);
    rocking = wave * 0.05 * detail.z;
    vec4 before = clamp(stages(), 0.0, 1.0);
    vec3 up = normalize(vec3(-wave.x * 0.5, 1.0, -wave.y * 0.5));
    float mirror = clamp((0.03 + 0.97 * pow(1.0 - max(dot(up, way), 0.0), 5.0)) * 1.25, 0.0, 1.0);
    vec4 all = vec4(mix(before.rgb, mirrored, mirror * detail.z * 0.85), mix(before.a, 1.0, mirror * detail.z));
    vec2 fine = textureGrad(patterns, vec3(world.xz * 1.9 + seconds * vec2(0.11, 0.05), WATER_PATTERN), across * 1.9, along * 1.9).rg + textureGrad(patterns, vec3(world.zx * 3.1 + seconds * vec2(-0.09, 0.13), WATER_PATTERN), across.yx * 3.1, along.yx * 3.1).gr - 1.0;
    vec2 slope = wave * 0.9 + fine * 1.3;
    float spark = pow(max(dot(normalize(vec3(-slope.x, 1.0, -slope.y)), normalize(way + to_sun.xyz)), 0.0), 800.0);
    float shadow = strength.x > 0.0 ? mix(1.0, sun_reaches(vec3(0.0, 1.0, 0.0)), strength.x) : 1.0;
    all.rgb += vec3(1.0, 0.95, 0.82) * min(spark * 1.3, 0.85) * shadow * detail.z;
    vec2 at = gl_FragCoord.xy * screen.xy, side = screen.xy * 1.5;
    float below = (below_water(at + side) + below_water(at + vec2(-side.x, side.y)) + below_water(at + vec2(side.x, -side.y)) + below_water(at - side)) * 0.25;
    float edge = smoothstep(0.0, 0.3, below), foam = (1.0 - smoothstep(0.02, 0.2, below)) * smoothstep(0.42, 0.62, grain(world.xz * 4.0 + vec2(seconds * 0.3, 0.0)) + 0.18 * sin(seconds * 0.9 + grain(world.xz * 0.5) * 6.0));
    all.rgb = mix(all.rgb, vec3(0.8, 0.86, 0.88) * (0.6 + 0.4 * shadow), foam * 0.3 * detail.z);
    all.a *= mix(1.0, edge, detail.z * 0.9);
    return all;
}
#endif

const float DEEP = 0.14, LEVEL = 128.0 / 255.0;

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

#ifdef LOOKS
bool snows()
{
    return season.x == WINTER && season.y > 0.0;
}

float open_sky()
{
    vec3 at = (roof_space * vec4(world + vec3(0.0, 0.4, 0.0), 1.0)).xyz;
    if (max(abs(at.x), abs(at.y)) > 0.99)
        return 1.0;
    vec2 middle = vec2(at.x * 0.5 + 0.5, 0.5 - at.y * 0.5);
    float open = 0.0;
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++)
            open += textureLod(roof_map, vec3(middle + vec2(x, y) * 1.5 / 1024.0, clamp(at.z, 0.0, 1.0)), 0.0);
    return open / 9.0;
}

float calm_grain(vec2 at)
{
    vec2 wide = fwidth(at);
    return mix(grain(at), 0.5, smoothstep(0.15, 0.6, max(wide.x, wide.y)));
}

float drifts(vec2 at)
{
    return calm_grain(at * 0.23) * 0.5 + calm_grain(at * 0.9 + 7.3) * 0.32 + calm_grain(at * 3.7) * 0.18;
}

vec3 glitter(vec3 look_at, float far)
{
    float size = 0.011 * exp2(floor(log2(max(far, 2.0) * 0.5)));
    vec2 cell = floor(world.xz / size), part = fract(world.xz / size) - 0.5;
    vec3 chance = fract(sin(vec3(dot(cell, vec2(127.1, 311.7)), dot(cell, vec2(269.5, 183.3)), dot(cell, vec2(419.2, 371.9)))) * 43758.5453);
    float turn = fract(chance.x * 7.0 + dot(look_at, vec3(9.1, 5.7, 7.3)) * (0.6 + chance.y)), towards = 0.5 + 0.5 * dot(normalize(look_at.xz + vec2(1e-4)), -to_sun.xz);
    float shine = smoothstep(0.86, 0.97, turn) * step(0.55, chance.z) * (0.35 + 0.65 * towards);
    return vec3(1.0, 0.98, 0.93) * shine * (1.0 - smoothstep(0.15, 0.5, length(part))) * (1.0 - smoothstep(18.0, 40.0, far));
}

const float SINKS = 0.2;

float hollow(vec2 at)
{
    return (textureLod(pictures[8], at / track_place.z, 0.0).r - LEVEL) / LEVEL * SINKS;
}

float even_hollow(vec2 at)
{
    const float wide = 0.03;
    return (hollow(at) * 2.0 + hollow(at + vec2(wide, wide)) + hollow(at + vec2(-wide, wide)) + hollow(at + vec2(wide, -wide)) + hollow(at - vec2(wide, wide))) / 6.0 + (grain(at * 4.0) + 0.5 * grain(at * 11.0)) * 0.014;
}

const vec3 FRESH = vec3(1.0, 0.94, 0.84), FRESH_ABOVE = vec3(0.95, 0.97, 1.0);

vec4 wintry(vec4 surface)
{
    float bright = min(surface.r, min(surface.g, surface.b)), dull = max(surface.r, max(surface.g, surface.b)) - bright, far = distance(looker.xyz, world);
    float white = smoothstep(0.42, 0.62, bright) * (1.0 - smoothstep(0.16, 0.3, dull)), up = dot(normal, normal) > 0.0 ? normalize(normal).y : 1.0;
    float open = open_sky(), depth_of_snow = drifts(world.xz) + 0.35 * white, least = 1.02 - 0.82 * season.y;
    float fresh = open * smoothstep(0.62, 0.82, up) * smoothstep(least, least + 0.16, depth_of_snow);
    float cover = max(white, fresh);
    vec2 aside = abs(world.xz - track_place.xy) / track_place.z;
    float near = 1.0 - smoothstep(0.36, 0.46, max(aside.x, aside.y));
    covered = cover * season.y;
    vec3 shown = mix(surface.rgb, FRESH * (1.04 + 0.1 * calm_grain(world.xz * 2.3)), fresh * (1.0 - 0.4 * white));
    if (cover <= 0.0)
        return surface;
    vec3 look_at = normalize(looker.xyz - world);
    if (near > 0.0) {
        vec2 step_along = -look_at.xz / max(look_at.y, 0.22) * SINKS / 24.0, at = world.xz;
        float deep = 0.0;
        for (int i = 0; i < 24 && hollow(at) < -deep; i++) {
            at += step_along;
            deep += SINKS / 24.0;
        }
        const float wide = 0.035;
        float here = even_hollow(at), pressed = clamp(-here / SINKS, 0.0, 1.0);
        vec3 slope = normalize(vec3(here - even_hollow(at + vec2(wide, 0.0)), wide, here - even_hollow(at + vec2(0.0, wide))));
        float light = (0.25 + 0.75 * max(dot(slope, to_sun.xyz), 0.0)) / (0.25 + 0.75 * to_sun.y);
        float shut = clamp((hollow(at + to_sun.xz * 0.12) - hollow(at)) / SINKS, 0.0, 1.0);
        vec3 pit = mix(vec3(1.0), vec3(0.5, 0.6, 0.76), max(pressed * 0.7, shut));
        shown = mix(shown, shown * clamp(light, 0.4, 1.5) * pit, near * max(cover, 0.35 * pressed));
    }
    sparkle = glitter(look_at, far) * cover * season.y;
    return vec4(mix(surface.rgb, shown, max(season.y, fresh)), surface.a);
}

vec3 dusted(vec3 surface, float kind)
{
    float up = dot(normal, normal) > 0.0 ? normalize(normal).y : 0.0, open = open_sky(), patches = calm_grain(world.xz * 1.7 + world.y) * 0.6 + calm_grain(world.xz * 6.0 - world.y * 2.0) * 0.4;
    float cover = kind == LEAVES ? smoothstep(0.75 - 0.5 * season.y, 1.0 - 0.4 * season.y, patches + 0.3 * up) * 0.8 : smoothstep(0.35, 0.7, up + (patches - 0.5) * 0.45) * min(1.0, season.y * 1.4);
    covered = cover * open;
    sparkle = kind == LEAVES ? vec3(0.0) : glitter(normalize(looker.xyz - world), distance(looker.xyz, world)) * covered * season.y;
    return mix(surface, clamp(FRESH_ABOVE * lit_color.rgb * 1.12 * (0.93 + 0.12 * patches), 0.0, 1.0), covered);
}
#endif

#ifdef EARTH
const float SPRING = 3.0;

float trodden(vec2 at)
{
    return smoothstep(0.6, 0.92, 1.0 - textureLod(pictures[8], at / track_place.z, 0.0).r / LEVEL);
}

vec3 marked(vec3 surface)
{
    vec2 aside = abs(world.xz - track_place.xy) / track_place.z;
    float near = (1.0 - smoothstep(0.36, 0.46, max(aside.x, aside.y))) * max(sandy, bare * 0.85) * season.y;
    if (near <= 0.02)
        return surface;
    float deep = trodden(world.xz), slope = dot(vec2(trodden(world.xz + vec2(0.05, 0.0)), trodden(world.xz + vec2(0.0, 0.05))) - deep, normalize(to_sun.xz + 0.0001));
    return surface * mix(1.0, clamp(1.0 - 0.4 * deep + 0.55 * slope, 0.55, 1.3), near);
}

vec3 wetted(vec3 surface)
{
    float above = world.y - season.w, zone = 1.0 - smoothstep(1.6, 3.4, above);
    if (season.x != SPRING || zone <= 0.0 || above < -0.4)
        return surface;
    vec3 up = normalize(cross(dFdy(world), dFdx(world))), look_at = normalize(looker.xyz - world);
    up *= sign(up.y);
    float patches = calm_grain(world.xz * 0.33) * 0.7 + calm_grain(world.xz * 1.3 + 5.0) * 0.3, shore = 1.0 - smoothstep(0.2, 0.75, above + 0.35 * patches);
    float puddle = smoothstep(0.6, 0.66, patches) * smoothstep(0.985, 0.997, up.y) * smoothstep(0.35, 0.7, bare) * zone, wet = max(max(shore, puddle), 0.55 * zone * bare) * season.y;
    float facing = 1.0 - max(look_at.y, 0.0), mirror = 0.12 + 0.6 * facing * facing * facing, shine = pow(max(dot(reflect(-look_at, vec3(0.0, 1.0, 0.0)), to_sun.xyz), 0.0), 300.0);
    vec3 dark = surface * mix(vec3(1.0), vec3(0.56, 0.54, 0.52), wet), sky_seen = mix(fog_color.rgb, vec3(0.55, 0.72, 0.95), 0.35);
    dark = mix(dark, sky_seen, mirror * puddle * season.y);
    sparkle += vec3(1.0, 0.95, 0.85) * shine * puddle * season.y;
    return mix(dark, sky_seen, 0.16 * mirror * shore * season.y);
}
#endif

vec4 covering(vec4 surface)
{
#ifdef LOOKS
    if (snows() && limits.z > 0.0)
        return wintry(surface);
#endif
#ifdef EARTH
    if (season.y > 0.0 && limits.z > 0.0)
        surface.rgb = wetted(marked(surface.rgb));
#endif
    return snowy(surface);
}

vec4 ground(int kind)
{
    vec4 mask = look(0, place(0)), first = look(1, place(1)), second = layer(2, look(2, place(2)), kind == 1 ? 1.0 - mask.g : mask.g), third = layer(3, look(3, place(3)), kind == 1 ? mask.g : mask.b), over;
    if (kind == 1) {
        vec4 more = first;
        vec4 mixed = mix(second, third, mask.g);
        mixed = mix(mixed, layer(4, texture(pictures[4], place(3)), mask.b), mask.b);
        mixed = mix(mixed, layer(5, texture(pictures[5], place(3)), more.r), more.r);
#ifdef MAP
        grass = mix(mix(mixed, layer(6, texture(pictures[6], place(3)), more.g), more.g), layer(7, texture(pictures[7], place(3)), more.b), more.b).a;
#endif
        mixed = mix(mixed, layer(6, texture(pictures[6], place(3)), more.g), more.g);
        over = mix(mixed, layer(7, texture(pictures[7], place(3)), more.b), more.b);
    } else {
        vec4 mixed = mix(layer(1, first, 1.0 - mask.g), second, mask.g);
#ifdef MAP
        grass = mix(mixed.a, third.a, mask.b);
#endif
        over = kind == 2 ? mix(mixed, third, mask.b) : vec4(mix(mixed.rgb, third.rgb, mask.b), 1.0);
    }
    over = covering(over);
    if (kind == 1)
        return over;
    if (kind == 2)
        return over * color * mask.a * 2.0;
    if (kind == 3)
        return vec4(over.rgb * color.rgb * mask.a * 2.0, clamp(clamp(mask.g + mask.b, 0.0, 1.0) + mask.r, 0.0, 1.0));
    vec4 lit = vec4(over.rgb, clamp(limits.y + mask.a, 0.0, 1.0)) * color;
    return lit * lit.a * 2.0;
}

void main()
{
    if (fog_and_clip.y < 0.0)
        discard;
#ifdef LOOKS
    light_up();
#endif
#ifdef WATER
    vec4 found = clamp(watery(), 0.0, 1.0);
#else
    vec4 found = clamp(ON_GROUND ? ground(options.x) : stages(), 0.0, 1.0);
#endif
#if defined(LOOKS) && !defined(WATER) && !defined(MAP)
    if (crown.w > 0.0 && detail.y > 0.0) {
        vec2 size = vec2(textureSize(pictures[0], 0)), across = dFdx(place(0)) * size, along = dFdy(place(0)) * size;
        found.a = clamp(found.a * (1.0 + 0.2 * detail.y * clamp(0.5 * log2(max(dot(across, across), dot(along, along)) + 0.0001), 0.0, 3.0)), 0.0, 1.0);
    }
#endif
    if (options.w != 0 && floor(found.a * 255.0 + 0.5) < limits.x)
        discard;
#if defined(LOOKS) && !defined(WATER)
    if (limits.w > 0.0 && !ON_GROUND && snows())
        found.rgb = dusted(found.rgb, limits.z);
    if (!ON_GROUND && kind_at(0) > 0.0 && limits.z > 0.0)
        found.rgb = detailed(found.rgb, kind_at(0), place(0));
    vec3 before = found.rgb;
    if (limits.z > 0.0 && shade.a > 0.5)
        found.rgb *= brightness(limits.z, ON_GROUND ? smoothstep(0.3, 1.0, texture(pictures[0], place(0)).a * 2.0) : 1.0);
    if (crown.w > 0.0 && detail.y > 0.0)
        found.rgb = clamp(leafy(found.rgb), 0.0, 1.0);
    found.rgb += sparkle * sunlit * (1.0 - found.rgb);
    if (lamp_look.x > 0.0 && limits.z > 0.0)
        found.rgb = clamp(lamps_on(found.rgb, before), 0.0, 1.0);
    if (lamp_look.z > 0.0 && !ON_GROUND)
        found.rgb = kind_at(0) > 0.0 ? layer(0, vec4(1.0), 0.0).rgb * (0.4 + 0.6 * dot(found.rgb, vec3(0.3, 0.59, 0.11))) : vec3(dot(found.rgb, vec3(0.3, 0.59, 0.11)));
#endif
#ifdef MAP
    result = found;
    kind_result = vec4(grass, 0.0, 0.0, found.a);
    return;
#endif
    vec3 shown = mix(fog_color.rgb, found.rgb, fog_and_clip.x);
    if (mood.x > 0.0) {
        float away = distance(eye.xyz, world);
        shown = mix(vec3(dot(shown, vec3(0.3, 0.59, 0.11))), shown, 1.0 - 0.28 * mood.x) * mix(vec3(1.0), vec3(0.95, 0.99, 1.05), mood.x);
        shown = mix(shown, haze.rgb, mood.y * (1.0 - exp(-away / eye.w)));
        shown = mix(shown, shown * 0.93 + vec3(0.045, 0.055, 0.075), mood.w);
    }
    result = vec4(shown, found.a);
}
