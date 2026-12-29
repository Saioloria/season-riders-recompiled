#version 450

layout(set = 2, binding = 0) uniform sampler2D picture;
layout(set = 2, binding = 1) uniform sampler2D glow;

layout(set = 3, binding = 0) uniform Finish {
    vec4 amount;
    vec4 sun_at;
    vec4 sun_color;
    vec4 gain;
    vec4 texel;
};

layout(location = 0) in vec2 place;

layout(location = 0) out vec4 result;

void main()
{
    vec4 found = texelFetch(picture, ivec2(gl_FragCoord.xy), 0);
    vec3 shown = found.rgb;
    if (amount.x > 0.0) {
        vec4 around = textureLod(glow, place, 0.0);
        vec3 added = around.rgb * 0.35 * amount.x + sun_color.rgb * around.a * sun_at.z * amount.x;
        shown += added * (1.0 - shown);
    }
    if (amount.y > 0.0) {
        vec3 graded = mix(vec3(dot(shown, vec3(0.3, 0.59, 0.11))), shown, gain.w) * gain.rgb;
        shown = mix(shown, clamp(graded, 0.0, 1.0), amount.y);
    }
    result = vec4(shown, found.a);
}
