in vec2 at;
in vec4 paint, shape;
in vec2 kind;
out vec4 color;

uniform sampler2D picture;

void main()
{
    float cover = 1.0;
    if (kind.x > 1.5) {
        color = texture(picture, at) * paint;
        return;
    }
    if (kind.x > 0.5) {
        cover = texture(picture, at).a;
    } else {
        vec2 q = abs(at) - shape.xy + shape.z;
        float d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - shape.z;
        cover = clamp(0.5 - d, 0.0, 1.0);
        if (shape.w > 0.0)
            cover -= clamp(0.5 - d - shape.w, 0.0, 1.0);
        if (kind.y > 0.0)
            cover = smoothstep(kind.y, -kind.y, d);
    }
    color = vec4(paint.rgb, paint.a * cover);
}
