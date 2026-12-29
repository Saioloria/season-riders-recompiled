#version 450

layout(location = 0) out vec2 out_place;

void main()
{
    out_place = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2));
    gl_Position = vec4(out_place.x * 2.0 - 1.0, 1.0 - out_place.y * 2.0, 0.0, 1.0);
}
