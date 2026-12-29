#version 450

const int SPOTS = 64;

layout(set = 1, binding = 0) uniform Spots {
    mat4 space;
    vec4 spots[SPOTS];
};

layout(location = 0) out vec2 out_place;

void main()
{
    vec4 spot = spots[gl_InstanceIndex];
    out_place = vec2(float(gl_VertexIndex & 1), float(gl_VertexIndex >> 1)) * 2.0 - 1.0;
    gl_Position = space * vec4(spot.x + out_place.x * spot.w, spot.y, spot.z + out_place.y * spot.w, 1.0);
}
