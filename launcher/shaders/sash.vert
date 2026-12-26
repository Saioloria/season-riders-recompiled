out vec2 at;

void main()
{
    vec2 corner = vec2(gl_VertexID % 2, gl_VertexID / 2);
    at = mix(vec2(1350.0, 336.0), vec2(2081.0, 855.0), corner);
    vec2 u = at / ROOM;
    gl_Position = vec4(u.x * 2.0 - 1.0, 1.0 - u.y * 2.0, 0.0, 1.0);
}
