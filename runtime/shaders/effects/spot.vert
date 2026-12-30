#version 450

layout(set = 1, binding = 0) uniform Spots {
    mat4 space;
    vec4 spots[64];
};

layout(location = 0) out vec3 place;

void main()
{
    vec4 spot = spots[gl_InstanceIndex];
    place = vec3(float(gl_VertexIndex & 1) * 2.0 - 1.0, float(gl_VertexIndex >> 1) * 2.0 - 1.0, 0.0);
    gl_Position = space * vec4(spot.xyz + vec3(place.x, 0.0, place.y) * spot.w, 1.0);
    place.z = gl_Position.z;
}
