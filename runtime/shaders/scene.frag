#version 450

layout(set = 2, binding = 0) uniform sampler2D pictures[8];

layout(set = 3, binding = 0) uniform Pixel {
    vec4 factor;
    vec4 fog_color;
    vec4 bump;
    ivec4 color_stage[2];
    ivec4 alpha_stage[2];
    ivec4 options;
    vec4 limits;
};

layout(location = 0) in vec4 color;
layout(location = 1) in vec4 places[4];
layout(location = 5) in vec2 fog_and_clip;

layout(location = 0) out vec4 result;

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
            continue;
        }
        vec4 mixed = combine(color_stage[i].x, argument(color_stage[i].y, picture, current), argument(color_stage[i].z, picture, current), current);
        float alpha = combine(alpha_stage[i].x, argument(alpha_stage[i].y, picture, current), argument(alpha_stage[i].z, picture, current), current).a;
        current = vec4(mixed.rgb, alpha);
    }
    return current;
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
        return mix(mixed, texture(pictures[7], place(3)), more.b);
    }
    vec4 mixed = mix(first, second, mask.g);
    if (kind == 2)
        return mix(mixed, third, mask.b) * color * mask.a * 2.0;
    vec3 all = mix(mixed.rgb, third.rgb, mask.b);
    if (kind == 3)
        return vec4(all * color.rgb * mask.a * 2.0, clamp(clamp(mask.g + mask.b, 0.0, 1.0) + mask.r, 0.0, 1.0));
    vec4 lit = vec4(all, clamp(limits.y + mask.a, 0.0, 1.0)) * color;
    return lit * lit.a * 2.0;
}

void main()
{
    if (fog_and_clip.y < 0.0)
        discard;
    vec4 found = clamp(options.x == 0 ? stages() : ground(options.x), 0.0, 1.0);
    if (options.w != 0 && floor(found.a * 255.0 + 0.5) < limits.x)
        discard;
    result = vec4(mix(fog_color.rgb, found.rgb, fog_and_clip.x), found.a);
}
