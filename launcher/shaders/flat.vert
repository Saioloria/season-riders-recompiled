layout(location = 0) in vec2 place;
layout(location = 1) in vec2 from;
layout(location = 2) in vec4 tint;
layout(location = 3) in float kind;
out vec2 at, spot;
out vec4 paint;
flat out float how;
uniform vec2 window;

void main()
{
    at = from;
    spot = place;
    paint = tint;
    how = kind;
    gl_Position = vec4(place.x / window.x * 2.0 - 1.0, 1.0 - place.y / window.y * 2.0, 0.0, 1.0);
}
