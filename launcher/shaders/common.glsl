const vec2 ROOM = vec2(2560.0, 1440.0);

vec3 decode(vec3 stored)
{
    vec3 e = pow(stored, vec3(2.2));
    return e / max(1.0 - e, 0.004);
}

float hash(vec2 p)
{
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float grain(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}

float clouds(vec2 p)
{
    return grain(p) * 0.5 + grain(p * 2.03 + 7.1) * 0.27 + grain(p * 4.1 + 3.7) * 0.15 + grain(p * 8.3 + 1.9) * 0.08;
}

vec4 drawn(sampler2D picture, vec2 at)
{
    return texture(picture, vec2(at.x, 1.0 - at.y));
}
