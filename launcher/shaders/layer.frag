layout(location = 0) out vec4 a;
layout(location = 1) out vec4 b;
layout(location = 2) out vec4 c;
layout(location = 3) out vec4 d;

uniform sampler2DArray source;
uniform int inputs;
layout(std140) uniform Layer {
    mat4 weights[576];
    vec4 bias[4];
    vec4 slope[4];
};

vec4 bend(vec4 value, vec4 factor)
{
    return max(value, 0.0) + factor * min(value, 0.0);
}

void main()
{
    ivec2 here = ivec2(gl_FragCoord.xy), last = textureSize(source, 0).xy - 1;
    a = bias[0];
    b = bias[1];
    c = bias[2];
    d = bias[3];
    for (int near = 0; near < 9; near++) {
        ivec2 place = clamp(here + ivec2(near % 3 - 1, near / 3 - 1), ivec2(0), last);
        for (int i = 0; i < inputs; i++) {
            vec4 value = texelFetch(source, ivec3(place, i), 0);
            int first = (near * 16 + i) * 4;
            a += weights[first] * value;
            b += weights[first + 1] * value;
            c += weights[first + 2] * value;
            d += weights[first + 3] * value;
        }
    }
    a = bend(a, slope[0]);
    b = bend(b, slope[1]);
    c = bend(c, slope[2]);
    d = bend(d, slope[3]);
}
