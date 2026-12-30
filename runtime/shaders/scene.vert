#version 450

layout(set = 1, binding = 0) uniform Vertex {
    mat4 view;
    mat4 projection;
    mat4 normals;
    mat4 textures[4];
    vec4 clip_plane;
    vec4 light_direction;
    vec4 light_diffuse;
    vec4 base;
    vec4 material_diffuse;
    vec4 fog;
    vec4 screen;
    ivec4 flags;
    ivec4 coordinates;
    ivec4 transforms;
    mat4 world;
};

#ifdef EFFECTS
layout(set = 1, binding = 1) uniform Wind {
    vec4 wind;
};

#include "parts/wind.glsl"
#endif

layout(location = 0) in vec4 place;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec4 color;
layout(location = 3) in vec2 set0;
layout(location = 4) in vec2 set1;
layout(location = 5) in vec2 set2;
layout(location = 6) in vec2 set3;

layout(location = 0) out vec4 out_color;
layout(location = 1) out vec4 out_places[4];
layout(location = 5) out vec2 out_fog_and_clip;
layout(location = 6) out vec3 out_world;
#ifdef EFFECTS
layout(location = 7) out vec3 out_normal;
layout(location = 8) out vec4 out_ambient;
layout(location = 9) out vec4 out_turned;
layout(location = 10) out vec3 out_gain;
layout(location = 11) flat out vec3 out_light;
#endif

const int ON_SCREEN = 1, HAS_COLOR = 2, LIT = 4, FOG = 8, RANGE = 16, CLIPPED = 32;

vec2 texture_set(int number)
{
    return number == 0 ? set0 : number == 1 ? set1 : number == 2 ? set2 : set3;
}

vec4 texture_place(int stage, vec4 in_view, vec3 turned)
{
    int source = coordinates[stage] >> 16, count = transforms[stage] & 0xFF;
    vec4 from = source == 1 ? vec4(turned, 1.0) : source == 2 ? vec4(in_view.xyz, 1.0) : vec4(texture_set(coordinates[stage] & 7), 1.0, 0.0);
    vec4 result = count == 0 ? from : textures[stage] * from;
    bool divided = (transforms[stage] & 0x100) != 0;
    return vec4(result.xy, divided ? (count == 4 ? result.w : result.z) : 1.0, 0.0);
}

void main()
{
    vec4 own = (flags.x & HAS_COLOR) != 0 ? color.bgra : vec4(1.0);
    out_fog_and_clip = vec2(1.0);
    out_world = vec3(0.0);
#ifdef EFFECTS
    out_normal = out_gain = out_light = vec3(0.0);
    out_ambient = out_turned = vec4(0.0);
#endif
    if ((flags.x & ON_SCREEN) != 0) {
        float depth = place.w != 0.0 ? 1.0 / place.w : 1.0;
        vec2 at = vec2(place.x * screen.z - 1.0, 1.0 - place.y * screen.w);
        gl_Position = vec4(at * depth, place.z * depth, depth);
        out_color = own;
        for (int i = 0; i < 4; i++)
            out_places[i] = vec4(texture_set(coordinates[i] & 7), 1.0, 0.0);
    } else {
        vec4 in_view = view * vec4(place.xyz, 1.0);
        vec3 turned = mat3(normals) * normal;
        gl_Position = projection * in_view;
        out_world = (world * vec4(place.xyz, 1.0)).xyz;
#ifdef EFFECTS
        if (wind.z > 0.5) {
            vec3 off = swayed(out_world, world[3].xyz, set0.y, wind) - out_world;
            out_world += off;
            in_view.xyz += mat3(view) * inverse(mat3(world)) * off;
            gl_Position = projection * in_view;
        }
#endif
        if ((flags.x & LIT) != 0) {
            vec4 surface = (flags.x & HAS_COLOR) != 0 ? own : material_diffuse;
            out_color = vec4(clamp(base.rgb + max(dot(turned, light_direction.xyz), 0.0) * light_diffuse.rgb * surface.rgb, 0.0, 1.0), surface.a);
#ifdef EFFECTS
            out_normal = mat3(world) * normal;
            out_ambient = vec4(base.rgb, 1.0);
            out_turned = vec4(turned, length(turned));
            out_gain = light_diffuse.rgb * surface.rgb;
            out_light = light_direction.xyz;
#endif
        } else {
            out_color = own;
        }
        if ((flags.x & FOG) != 0) {
            float away = (flags.x & RANGE) != 0 ? length(in_view.xyz) : abs(in_view.z);
            out_fog_and_clip.x = clamp((fog.y - away) / (fog.y - fog.x), 0.0, 1.0);
        }
        if ((flags.x & CLIPPED) != 0)
            out_fog_and_clip.y = dot(clip_plane, vec4(place.xyz, 1.0));
        for (int i = 0; i < 4; i++)
            out_places[i] = texture_place(i, in_view, turned);
    }
    gl_Position.xy += screen.xy * gl_Position.w;
}
