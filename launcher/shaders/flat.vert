layout(location = 0) in vec2 place;
layout(location = 1) in vec2 from;
layout(location = 2) in vec4 tint;
layout(location = 3) in vec4 box;
layout(location = 4) in vec2 style;
out vec2 at;
out vec4 paint, shape;
out vec2 kind;
uniform vec2 window;

void main()
{
    at = from;
    paint = tint;
    shape = box;
    kind = style;
    gl_Position = vec4(place.x / window.x * 2.0 - 1.0, 1.0 - place.y / window.y * 2.0, 0.0, 1.0);
}
