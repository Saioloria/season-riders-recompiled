out vec4 color;

uniform sampler2DArray source, first;
uniform int margin, times;

vec3 sharp(ivec2 place)
{
    ivec2 from = place / 4 + margin;
    int part = place.y % 4 * 4 + place.x % 4;
    vec3 value = texelFetch(first, ivec3(from, 0), 0).rgb;
    for (int i = 0; i < 3; i++) {
        int number = i * 16 + part;
        value[i] += texelFetch(source, ivec3(from, number / 4), 0)[number % 4];
    }
    return clamp(value, 0.0, 1.0);
}

void main()
{
    ivec2 here = ivec2(gl_FragCoord.xy);
    int step = 4 / times;
    vec3 sum = vec3(0.0);
    for (int y = 0; y < step; y++)
        for (int x = 0; x < step; x++)
            sum += sharp(here * step + ivec2(x, y));
    color = vec4(sum / float(step * step), 1.0);
}
